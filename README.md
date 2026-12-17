# minijvm

A Java virtual machine written from scratch in C++20. The stock `javac` compiles
a program; minijvm loads the `.class` files and runs them, and the output and
exit code match the real `java` command for programs inside its scope.

This is version 1: a bytecode interpreter for integer types, objects, arrays and
strings, with its own small standard library. Floating point, exception
handling, threads and a garbage collector are not in it yet (see
[Known limits](#known-limits)).

```console
$ javac --release 21 -XDstringConcat=inline -d classes Hello.java
$ build/minijvm -cp classes Hello
Hello, world!
```

## Building

Requirements: CMake 3.20 or newer, a C++20 compiler (clang, or gcc 12 or
newer), Python 3.7 or newer (tests only) and
JDK 21 (`javac` builds minijvm's standard library; `java` is used by the tests
to compare against).

```sh
cmake -S . -B build
cmake --build build -j
```

CMake finds `javac` through `JAVA_HOME`, `~/.local/jdk-21/bin` or `PATH`. The
build compiles with `-Wall -Wextra -Werror` (switch `-Werror` off with
`-DMINIJVM_WERROR=OFF`). There are no dependencies apart from doctest, which is
vendored in `third_party/doctest` with its MIT license.

Tested on macOS 27 (arm64) with Apple clang 21 and Temurin JDK 21.0.13. Linux
with gcc 12 or newer is a target but has not been built yet; see
[Linux notes](#linux-notes).

## Linux notes

The code and scripts have been reviewed for Linux and gcc, but **no Linux or
gcc build has been run** (this was written on a Mac without either). What was
done, and what to expect:

- **Portable code.** The only OS interfaces are POSIX: `mmap`/`munmap`
  (`<sys/mman.h>`) and `write` (`<unistd.h>`). Nothing is macOS-specific, and
  there are no compiler extensions (no computed goto, no `__builtin`s, no
  attributes). CMake uses no Apple- or clang-only flags. Code that reads bytes
  never relies on `char` being signed (it is unsigned on Linux arm64), and
  nothing assumes `int64_t` is `long long` (on Linux it is `long`).
- **Headers.** libstdc++ pulls in fewer headers indirectly than libc++, so
  every file includes what it uses. This was checked by a script that compares
  each file's `std::` names with its includes. Clang also compiles every file
  with `-D_LIBCPP_REMOVE_TRANSITIVE_INCLUDES`, which strips libc++'s indirect
  includes.
- **gcc warnings.** gcc's `-Wall -Wextra` turns on some warnings that clang's
  does not, and the build uses `-Werror`. Clang's versions of those warnings
  (implicit fallthrough, type-limit comparisons, function-cast types,
  pedantic) are clean. Locals that gcc's `-Wmaybe-uninitialized` might misread
  at `-O2` are initialised, and no reference is bound in the way that triggers
  gcc 13's `-Wdangling-reference` false positives. A newer gcc may still add a
  warning; configure with `-DMINIJVM_WERROR=OFF` to build anyway, and please
  report it.
- **JDK.** Distributions often make an older JDK the default `javac`. CMake and
  `difftest.py` check the version and stop with a clear message below 21. Point
  them at a JDK 21 with `JAVA_HOME` (for example
  `/usr/lib/jvm/java-21-openjdk-amd64`) or `cmake -DJAVAC=...`. A `javac`
  reached through `/usr/bin` and `/etc/alternatives` symlinks is resolved to
  its real JDK.
- **Heap reservation.** The heap is reserved up front with `mmap` at its
  `-Xmx` size (512 MiB by default), with `MAP_NORESERVE` so Linux's default
  overcommit heuristic accepts it however large it is. Under strict
  overcommit (`vm.overcommit_memory=2`, used on some servers and containers)
  the kernel ignores that flag and charges the whole reservation. If minijvm
  then fails with `cannot reserve N bytes for the heap`, lower `-Xmx`.
- **Sanitizers.** `-DMINIJVM_SANITIZE=ON` works with gcc too. On Linux, ASan
  also runs LeakSanitizer at exit. That check has never run (macOS has no
  LeakSanitizer), so a leak report would be a new finding. The VM owns its
  memory through `unique_ptr`, and every exit path returns through `main`.
  Set `ASAN_OPTIONS=detect_leaks=0` to separate leaks from other failures.
- **Scripts.** `tests/run_all.sh` is POSIX `sh` (it runs under dash, the
  `/bin/sh` of Debian and Ubuntu). It uses `getconf _NPROCESSORS_ONLN` for the
  job count. The Python scripts need Python 3.7 or newer and only the
  standard library. They read and write files as UTF-8 whatever the locale,
  and run `java` with `-Dstdout.encoding=UTF-8`, so `LANG=C` in a container
  does not change the comparison. Paths in the build and scripts match the
  files' exact case (macOS is case-insensitive by default; Linux is not).

On a Debian or Ubuntu machine, roughly:

```sh
sudo apt install g++ cmake python3 openjdk-21-jdk-headless
CXX=g++ JAVA_HOME=/usr/lib/jvm/java-21-openjdk-amd64 tests/run_all.sh --asan
```

## Running

```
minijvm [options] -cp <dir>[:<dir>...] <MainClass> [args...]

  -cp, -classpath, --class-path <dirs>   directories holding .class files
  -Xmx<size>                             heap limit, e.g. -Xmx64m (default 512m)
  -Xss<slots>                            stack size in 8-byte slots (default 1048576)
  --minilib <dir>                        minilib classes (default: the build directory;
                                         also settable with MINIJVM_MINILIB)
```

Programs must be compiled with `javac --release 21 -XDstringConcat=inline`.
Without the flag, javac compiles string concatenation to `invokedynamic`, which
v1 does not implement.

The main class may be written `pkg.Main` or `pkg/Main`. Exit status:

| status | meaning |
|---|---|
| 0, or the value passed to `System.exit` | normal completion |
| 1 | uncaught Java exception or error (printed as `java` prints it), main class or `main` method not found |
| 2 | minijvm cannot run the program: bad command line, or a feature this version does not implement (the message names the class, method and bytecode offset) |

## Design

```
src/classfile/   class file parser, constant pool, descriptors, opcode table
src/heap/        heap region, object and array layout
src/runtime/     Class/Field/Method, class loading and linking, strings, natives registry
src/interp/      interpreter, class initialisation, natives, main launcher
src/main.cpp     command line
minilib/         minijvm's own java.lang and java.io sources
tests/           unit tests, test programs, differential runner, program generator
```

### Class files

`parse_class_file` reads the whole JVMS chapter 4 format: all 17 constant pool
tags, fields, methods, and `Code` attributes with exception tables and line
numbers. It also parses `ConstantValue`, `Exceptions`, `SourceFile` and
`BootstrapMethods`; other attributes are kept as raw bytes. Every read is
bounds-checked, and every constant pool reference is checked for range and tag.
Names and descriptors are validated, as are the access flag combinations that
matter.

The parser then walks each method's bytecode. Every opcode must be defined and
fit in the code. Branch and switch targets must land on instruction starts,
local variable indices must be below `max_locals`, and each instruction's
constant pool operand must be a kind that instruction can use. This lets the
interpreter trust the structure of the code it runs. Any violation throws
`ClassFormatError` naming the file, the problem and the byte or bytecode
offset.

The parser accepts every class file in the JDK 21 image (28,125 files, with
`module-info` correctly rejected). It also survives 3,000 random corruptions
and every truncation of a sample class in the unit tests.

### Classes and linking

`Vm::load_class` looks in minilib first, then in the classpath directories.
Names under `java/` come only from minilib: minijvm never reads the JDK's
`lib/modules`. Loading a class loads its superclass and interfaces, checks
their kinds (no final superclass, no class as an interface) and detects
circularity.

Linking lays out the class:

- **Instance fields** follow the superclass's fields, largest first, each
  aligned to its size.
- **Static fields** each get an 8-byte slot in `Class::statics`.
- **Methods** get parsed descriptors.
- **The vtable** inherits the superclass's table, then overrides matching
  methods in place or appends new ones.

Array classes are created on demand. Field, method and interface-method
resolution follow JVMS 5.4.3, and the results are cached per constant pool
index in `Class::cp_cache`.

### Objects and the heap

Every object starts with a 16-byte header:

- the class pointer
- a 32-bit identity hash, assigned on first use and stored in the header so a
  moving collector can keep it stable
- 32 bits reserved for GC marks and lock state

Arrays add a 32-bit length; elements start at byte 24. Fields and elements are
read with `memcpy`-based helpers, so there are no aliasing or alignment
assumptions.

The heap is a single region reserved with `mmap` at its maximum size (`-Xmx`,
default 512 MiB). It is filled by bump allocation, and the OS commits zeroed
pages as they are touched. When an allocation does not fit, the VM raises
`java.lang.OutOfMemoryError: Java heap space`. The message states the limit,
how much is used, the size of the request, and that this version has no
collector.

### The interpreter

Java calls do not recurse in C++. Each `Thread` owns one contiguous slot stack
and a vector of `Frame`s, and a single dispatch loop pushes and pops frames.
Callee locals start where the caller pushed its arguments, so arguments are
never copied. Slots are 8 bytes; `long` uses two slots as the specification
says, so local indices match the bytecode. The C++ stack only grows when the VM
must run Java code to completion in the middle of an instruction, which means
`main` and `<clinit>`. That depth is bounded by the number of classes.

Supported instructions:

- every instruction for `int`, `long`, `boolean`, `byte`, `short` and `char`,
  with Java's wrap-around arithmetic, masked shift distances, and the
  `MIN_VALUE / -1` case
- arrays of all of those and of objects, including `multianewarray` and the
  `aastore` type check
- field access, with narrowing stores for `boolean`, `byte`, `char` and `short`
- `invokestatic`, `invokespecial` (constructors, private methods, `super.m()`),
  `invokevirtual` through the vtable, and `invokeinterface`
- `tableswitch` and `lookupswitch` (binary search)
- `checkcast` and `instanceof`, including array covariance
- `monitorenter`/`monitorexit` as null checks: there is only one thread

Class initialisation follows JVMS 5.5:

- It is triggered by `new`, `getstatic`, `putstatic` and `invokestatic`, on the
  class that declares the field or method (reading `Sub.x`, where `x` is
  declared in `Super`, initialises only `Super`).
- The superclass is initialised first. Then `ConstantValue` statics are set,
  then `<clinit>` runs.
- Interfaces are initialised only when one of their own non-constant fields is
  used.
- An exception in `<clinit>` becomes `ExceptionInInitializerError`, and later
  uses of the class get `NoClassDefFoundError`.

Natives are looked up by `class.name(descriptor)` in a registry and bound on
first call. minilib needs twelve: identity hash, clone, class name, intern,
arraycopy, two clocks, exit, `identityHashCode`, `raise`, write and flush.

### Exceptions in v1

The VM raises the exceptions Java requires itself: `NullPointerException`,
`ArrayIndexOutOfBoundsException`, `ArithmeticException` (`/ by zero`),
`ClassCastException`, `NegativeArraySizeException`, `ArrayStoreException`,
`StackOverflowError`, `OutOfMemoryError` and linkage errors. minilib raises
others, such as `NumberFormatException`, through the `System.raise` native.

There are no exception objects or handlers yet. An exception that nothing would
catch is reported like `java` reports it, then the VM exits with status 1:

```
Exception in thread "main" java.lang.ArithmeticException: / by zero
	at Errs.div(Errs.java:2)
	at Errs.main(Errs.java:5)
```

Before reporting, the VM checks every active frame's exception table. If a
handler would actually have caught the exception, it stops with status 2 and
says so, rather than silently doing something different from `java`. Code that
contains handlers runs fine as long as no exception reaches them.

### minilib

`minilib/` holds minijvm's own Java sources:

- `java.lang`: `Object`, `String`, `StringBuilder`, `Integer`, `Long`,
  `Character`, `Math`, `System`, plus the `Comparable` and `Cloneable`
  interfaces so user classes can implement them
- `java.io`: `PrintStream`

CMake compiles them with `javac --patch-module java.base=minilib
-XDstringConcat=inline` into `build/minilib/`. `String` holds a `char[]`, and
string literals are interned by the VM. `System.out` and `System.err` are
`PrintStream`s over file descriptors 1 and 2, whose `write` native encodes
UTF-8. stdout is buffered and flushed before anything is written to stderr,
and at exit.

### Built for what comes next

Some choices exist for later versions:

- **Garbage collection.** Objects are self-describing (class pointer in the
  header, array length), live in one region and keep their identity hash in
  the header, so a mark-compact or copying collector can walk and move them.
  Roots are in a few known places: `Class::statics`, the intern table, and
  each `Thread`'s slot stack and frames. The missing piece is knowing which
  stack slots hold references: a collector will need reference maps computed
  from the bytecode (as HotSpot's oop maps are) or tagged slots.
- **Threads.** Interpreter state lives in `Thread`, not in globals, and Java
  calls do not use the C++ stack. Class initialisation has an explicit state
  machine, ready to gain the per-class lock and waiting that JVMS 5.5
  describes. The header has bits reserved for lock state.
- **JIT.** Methods, resolution caches and frames are plain data that compiled
  code could share. A frame's layout (locals, then operand stack, in one
  contiguous region) is easy for compiled code to reproduce at transitions.

## Testing

```sh
tests/run_all.sh          # build, then unit tests + 49 programs + 300 generated programs
tests/run_all.sh --asan   # the same again on an ASan + UBSan build in build-asan/
cd build && ctest         # the same three suites through CTest
```

- **Unit tests** (`tests/unit`, doctest): the parser (valid files, every tag,
  every kind of malformation, all truncations, random corruption, all minilib
  classes); the runtime (heap, layout, vtables, interfaces, arrays, linkage
  errors, strings, allocation errors); and the interpreter. Interpreter tests
  use hand-assembled bytecode from a small in-test class writer
  (`class_builder.h`), so each test controls the exact instructions:
  arithmetic edge cases, switches, initialisation order, dispatch, arrays,
  exceptions, unsupported-opcode messages, stack overflow and out of memory.
  Planting bugs in the interpreter (a wrong shift mask, a missing
  initialisation trigger) makes them fail, as it should.
- **Programs** (`tests/programs`, 49): hand-written Java programs covering
  recursion, sorting, linked lists, deques, trees, hash maps, inheritance,
  abstract classes, interfaces, static and constructor initialisation order,
  inner, anonymous and local classes, nestmate private access, generics and
  bridge methods, 2D and 3D arrays, every switch form (including string
  switches), string building, `char`/`byte`/`short` arithmetic, boxing caches,
  `long` overflow, bit manipulation, dynamic programming, a check of
  `Character` against the JDK for all Latin-1 characters, and programs that end
  in uncaught exceptions or `System.exit`.
- **Differential runner** (`tests/difftest.py`): compiles every program with
  javac (in one JVM, via `tests/tools/BatchCompile.java`), runs each with
  `java` and `minijvm` in parallel, and fails on any difference in stdout or
  exit code.
- **Program generator** (`tests/genprog.py`, standard library only): writes
  random programs inside the v1 scope. Expressions are generated per Java type,
  so they always compile. Divisors are made non-zero, indices are reduced into
  range, loops are bounded and calls are acyclic, so every program terminates.
  About 6% deliberately end with an uncaught exception or `System.exit`.
  `difftest.py --generate N --seed S` runs them.

Results at the time of writing (macOS arm64):

- 36 unit test cases (719 assertions) pass on the release and sanitizer builds.
- All 49 programs match `java`.
- 2,000 generated programs (seeds 500000 to 501999) and the 300 in the
  standard run all match `java`.
- On the ASan + UBSan build, the unit tests, the 49 programs, 500 generated
  programs and a parse of the whole JDK class corpus run clean.
- Mutation check: of 8 interpreter bugs planted one at a time (wrong shift
  type, sign extension, remainder, switch bounds, array load, field narrowing,
  branch condition, switch default), all 8 were caught by 300 generated
  programs.

The generator found real bugs during development: three `Character` cases
outside Latin-1, which led to the Latin-1 check program, and through that two
real minilib differences (`getNumericValue` of superscripts and fractions, and
`"ß".toUpperCase()`). They are fixed.

Speed: on a call-heavy benchmark (`fib(32)`) minijvm takes 0.15 s against
0.19 s for HotSpot's interpreter-only mode (`java -Xint`). On an array loop it
takes 1.27 s against 0.75 s. No effort has gone into performance yet.

## Known limits

Things v1 does not do:

- **Floating point.** Any `float` or `double` instruction or constant stops the
  VM with status 2.
- **Exceptions.** No `athrow`, no handlers, no exception objects. Exceptions
  raised by the VM or minilib are reported as uncaught (status 1). If a handler
  would have caught one, the VM stops with status 2.
- **`invokedynamic`.** This rules out lambdas, method references, records'
  generated methods, pattern-matching switches and string concatenation unless
  `-XDstringConcat=inline` is used.
- **Interface default methods.** Calling one stops the VM. Static and abstract
  interface methods work.
- **No threads.** `synchronized` blocks run (monitors are no-ops), but there is
  no `Thread` class.
- **No garbage collector.** Allocation fails with `OutOfMemoryError` once
  `-Xmx` is used up, even if most objects are dead.
- **No reflection.** There is no `java.lang.Class`: `getClass()` and class
  literals (`Foo.class`) are not available.
- **No bytecode verifier.** The parser checks structure (see above), but
  operand types and stack depths are trusted, as produced by javac.
  Hand-crafted class files with type errors can make the VM misbehave.
- **No access control.** Private, protected and package access are not checked
  at link time, and the package-private overriding rule (JVMS 5.4.5) is
  ignored: a method overrides any same-named method above it.
- **No `jsr`/`ret`.** These only appear in pre-Java 6 class files.
- **Classpath.** Directories only; no JAR files. Class files must be versions 45
  to 69; preview class files are rejected.
- **Stack depth.** The `StackOverflowError` limit differs from HotSpot's, so a
  program that recurses very deeply may overflow in one VM and not the other.
- **`main`.** It must be declared in the main class itself (not inherited) and
  be `public static void main(String[])`.

minilib is deliberately small:

- **Missing classes.** Any class it lacks fails with `NoClassDefFoundError` and
  a note that minilib does not provide it. That includes all of `java.util`;
  `Boolean`, `Byte`, `Short`, `Number` and `Enum` (so no boxing of `boolean`,
  `byte` and `short`, and no enums); `Class`; `Thread`; all exception classes;
  and `String.format`/`printf`.
- **javac-generated calls.** Some code javac generates calls classes minilib
  does not have. `outer.new Inner()` calls `java.util.Objects.requireNonNull`,
  and enum switches need `Enum`.
- **Character data.** `Character` classification and case conversion, and
  therefore `String.toUpperCase`, `toLowerCase` and `equalsIgnoreCase`, are
  exact for ASCII and Latin-1 (U+0000 to U+00FF, checked against the JDK for
  all 256 characters) and wrong for most other characters.
- **Smaller classes.** `Integer`, `Long` and `Character` do not extend
  `Number`, and `String` does not implement `CharSequence`. Calls with the
  JDK's signatures still work, because the methods are declared with them.

Output differences that are by design or not worth matching:

- **Identity hash codes** differ from HotSpot's, so the default
  `Object.toString()` (`Foo@1b6d3586`) prints different digits.
- **Exception messages on stderr** are close to `java`'s but not identical.
  `NullPointerException` gives a short message instead of JDK 21's helpful
  ones, and `ClassCastException` omits the module and loader part. The first
  line's exception class, the stack trace lines and the exit status match. The
  tests compare stdout and the exit status, not stderr.
- **Output encoding.** minijvm always writes UTF-8. `java` uses the locale's
  encoding unless given `-Dstdout.encoding=UTF-8`, which the test runner passes.

Testing gaps:

- The gcc/Linux build has not been run (see [Linux notes](#linux-notes)).
- LeakSanitizer is not available on macOS, so leak checking has not been done.

## License

MIT; see [LICENSE](LICENSE). doctest is © Viktor Kirilov, MIT, see
`third_party/doctest/LICENSE.txt`.
