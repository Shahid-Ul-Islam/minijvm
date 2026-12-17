#include "interp/interpreter.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <utility>

#include "classfile/opcodes.h"
#include "util/error.h"

namespace minijvm {

// ------------------------------------------------------------ threads

Thread::Thread(Vm& v, size_t stack_slots, size_t frames_limit)
    : vm(v), stack(new Slot[stack_slots]), stack_end(stack.get() + stack_slots), max_frames(frames_limit) {
  // Reserved in full so Frame pointers stay valid while nested calls push.
  frames.reserve(frames_limit);
}

Slot* Thread::top() const { return frames.empty() ? stack.get() : frames.back().sp; }

namespace {

// ------------------------------------------------------------ exceptions

[[noreturn]] void throw_java(const char* class_name, std::string message) {
  throw JavaException(class_name, std::move(message));
}

[[noreturn]] void throw_npe(const std::string& what) {
  throw_java("java/lang/NullPointerException", what);
}

// Superclass chains of the throwables the VM and minilib raise, used to
// decide whether an exception-table entry would catch one of them.
const char* throwable_super(const std::string& name) {
  static const std::pair<const char*, const char*> kChains[] = {
      {"java/lang/Exception", "java/lang/Throwable"},
      {"java/lang/Error", "java/lang/Throwable"},
      {"java/lang/RuntimeException", "java/lang/Exception"},
      {"java/lang/ArithmeticException", "java/lang/RuntimeException"},
      {"java/lang/IndexOutOfBoundsException", "java/lang/RuntimeException"},
      {"java/lang/ArrayIndexOutOfBoundsException", "java/lang/IndexOutOfBoundsException"},
      {"java/lang/StringIndexOutOfBoundsException", "java/lang/IndexOutOfBoundsException"},
      {"java/lang/NullPointerException", "java/lang/RuntimeException"},
      {"java/lang/ClassCastException", "java/lang/RuntimeException"},
      {"java/lang/NegativeArraySizeException", "java/lang/RuntimeException"},
      {"java/lang/ArrayStoreException", "java/lang/RuntimeException"},
      {"java/lang/IllegalArgumentException", "java/lang/RuntimeException"},
      {"java/lang/NumberFormatException", "java/lang/IllegalArgumentException"},
      {"java/lang/CloneNotSupportedException", "java/lang/Exception"},
      {"java/lang/VirtualMachineError", "java/lang/Error"},
      {"java/lang/OutOfMemoryError", "java/lang/VirtualMachineError"},
      {"java/lang/StackOverflowError", "java/lang/VirtualMachineError"},
      {"java/lang/LinkageError", "java/lang/Error"},
      {"java/lang/NoClassDefFoundError", "java/lang/LinkageError"},
      {"java/lang/ClassFormatError", "java/lang/LinkageError"},
      {"java/lang/ClassCircularityError", "java/lang/LinkageError"},
      {"java/lang/VerifyError", "java/lang/LinkageError"},
      {"java/lang/UnsatisfiedLinkError", "java/lang/LinkageError"},
      {"java/lang/ExceptionInInitializerError", "java/lang/LinkageError"},
      {"java/lang/IncompatibleClassChangeError", "java/lang/LinkageError"},
      {"java/lang/NoSuchFieldError", "java/lang/IncompatibleClassChangeError"},
      {"java/lang/NoSuchMethodError", "java/lang/IncompatibleClassChangeError"},
      {"java/lang/AbstractMethodError", "java/lang/IncompatibleClassChangeError"},
      {"java/lang/InstantiationError", "java/lang/IncompatibleClassChangeError"},
  };
  for (const auto& [n, s] : kChains) {
    if (name == n) return s;
  }
  return nullptr;
}

bool is_kind_of(const std::string& exception, const std::string& ancestor) {
  std::string n = exception;
  while (true) {
    if (n == ancestor) return true;
    const char* s = throwable_super(n);
    if (!s) return false;
    n = s;
  }
}

std::string frame_description(const Frame& f) {
  const Method* m = f.method;
  std::string s = m->owner->java_name() + "." + m->name + "(";
  const std::string& src = m->owner->source_file();
  int line = m->line_for(f.pc);
  if (m->is_native()) {
    s += "Native Method";
  } else if (src.empty()) {
    s += "Unknown Source";
  } else {
    s += src;
    if (line >= 0) s += ":" + std::to_string(line);
  }
  return s + ")";
}

// Called with the throwing frame on top. Records the stack trace once, and
// stops the VM if a handler in frames [stop_depth, top] would catch the
// exception, since v1 cannot run handlers.
void on_exception(Thread& t, JavaException& e, size_t stop_depth) {
  if (!e.trace_captured) {
    for (size_t i = t.frames.size(); i-- > 0;) e.stack_trace.push_back(frame_description(t.frames[i]));
    e.trace_captured = true;
  }
  for (size_t i = t.frames.size(); i-- > stop_depth;) {
    const Frame& f = t.frames[i];
    if (!f.method->code) continue;
    for (const ExceptionTableEntry& h : f.method->code->exception_table) {
      if (f.pc < h.start_pc || f.pc >= h.end_pc) continue;
      bool catches = h.catch_type == 0 ||
                     is_kind_of(e.class_name(), f.method->owner->cp().class_name(h.catch_type));
      if (catches) {
        std::string what = h.catch_type == 0 ? "a finally/any handler"
                                             : "a handler for " + f.method->owner->cp().class_name(h.catch_type);
        throw UnsupportedError(e.java_string() + " thrown at " + frame_description(t.frames.back()) +
                               " would be caught by " + what + " in " + f.method->full_name() +
                               " (bytecode offset " + std::to_string(h.handler_pc) +
                               "); exception handling is not implemented in this version");
      }
    }
  }
}

// ------------------------------------------------------------ resolution

Class* resolve_class(Thread& t, Class* cur, uint16_t idx) {
  void*& cached = cur->cp_cache[idx];
  if (!cached) cached = t.vm.load_class(cur->cp().class_name(idx));
  return static_cast<Class*>(cached);
}

Field* resolve_field(Thread& t, Class* cur, uint16_t idx, bool want_static) {
  void*& cached = cur->cp_cache[idx];
  if (cached) return static_cast<Field*>(cached);
  const CpEntry& e = cur->cp().at(idx);
  MemberRef r = cur->cp().member_ref(idx);
  Class* c = resolve_class(t, cur, e.a);
  Field* f = c->find_field(r.name, r.descriptor);
  if (!f) throw_java("java/lang/NoSuchFieldError", c->java_name() + "." + std::string(r.name));
  if (f->is_static() != want_static) {
    throw_java("java/lang/IncompatibleClassChangeError",
               std::string(want_static ? "Expected static field " : "Expected non-static field ") +
                   c->java_name() + "." + f->name);
  }
  cached = f;
  return f;
}

enum class InvokeKind { Virtual, Special, Static, Interface };

Method* resolve_method(Thread& t, Class* cur, uint16_t idx, InvokeKind kind) {
  void*& cached = cur->cp_cache[idx];
  if (cached) return static_cast<Method*>(cached);
  const CpEntry& e = cur->cp().at(idx);
  MemberRef r = cur->cp().member_ref(idx);
  Class* c = resolve_class(t, cur, e.a);
  bool iface_ref = e.tag == CpTag::InterfaceMethodref;
  if (!iface_ref && c->is_interface()) {
    throw_java("java/lang/IncompatibleClassChangeError", "Found interface " + c->java_name() + ", but class was expected");
  }
  if (iface_ref && !c->is_interface()) {
    throw_java("java/lang/IncompatibleClassChangeError", "Found class " + c->java_name() + ", but interface was expected");
  }
  Method* m = iface_ref ? c->find_interface_method(r.name, r.descriptor) : c->find_method(r.name, r.descriptor);
  if (!m) {
    throw_java("java/lang/NoSuchMethodError", "'" + c->java_name() + "." + std::string(r.name) + std::string(r.descriptor) + "'");
  }
  if ((kind == InvokeKind::Static) != m->is_static()) {
    throw_java("java/lang/IncompatibleClassChangeError",
               std::string(kind == InvokeKind::Static ? "Expected static method '" : "Expecting non-static method '") +
                   m->full_name() + "'");
  }
  cached = m;
  return m;
}

// Selects the implementation for invokevirtual/invokeinterface.
Method* select_method(Class* receiver_class, Method* resolved) {
  if (resolved->vtable_index >= 0 && !resolved->owner->is_interface()) {
    return receiver_class->vtable[static_cast<size_t>(resolved->vtable_index)];
  }
  Method* m = receiver_class->select_virtual(resolved->name, resolved->descriptor);
  if (m) return m;
  if (!resolved->is_abstract() && resolved->owner->is_interface()) {
    throw UnsupportedError("default method " + resolved->full_name() + " would be invoked on " +
                           receiver_class->java_name() + "; interface default methods are not implemented in this version");
  }
  throw_java("java/lang/AbstractMethodError",
             "Receiver class " + receiver_class->java_name() + " does not define or inherit an implementation of the resolved method '" +
                 resolved->name + resolved->descriptor + "'");
}

Class* array_class_for_newarray(Thread& t, uint8_t atype) {
  static const char* kDesc[12] = {nullptr, nullptr, nullptr, nullptr, "Z", "C", "F", "D", "B", "S", "I", "J"};
  return t.vm.array_class_of(kDesc[atype]);
}

Class* array_class_of_component(Thread& t, Class* component) {
  if (component->is_array) return t.vm.load_class("[" + component->name);
  return t.vm.load_class("[L" + component->name + ";");
}

ArrayObject* new_multi_array(Thread& t, Class* array_class, const int32_t* counts, int dims) {
  ArrayObject* a = t.vm.new_array(array_class, counts[0]);
  if (dims > 1) {
    for (int32_t i = 0; i < counts[0]; ++i) {
      array_data<Object*>(a)[i] = new_multi_array(t, array_class->component, counts + 1, dims - 1);
    }
  }
  return a;
}

// ------------------------------------------------------------ frames

void push_frame(Thread& t, Method* m, Slot* args) {
  const CodeAttribute* c = m->code;
  Slot* stack = args + c->max_locals;
  if (stack + c->max_stack > t.stack_end || t.frames.size() >= t.max_frames) {
    throw_java("java/lang/StackOverflowError", "");
  }
  for (Slot* p = args + m->arg_slots; p < stack; ++p) p->raw = 0;
  t.frames.push_back(Frame{m, args, stack, stack, 0});
}

[[noreturn]] void unsupported_opcode(const Frame& f, uint32_t pc, uint8_t opc) {
  const char* why;
  switch (opc) {
    case op::athrow: why = "throwing exceptions is not implemented in this version"; break;
    case op::invokedynamic: why = "invokedynamic is not implemented (compile with -XDstringConcat=inline, avoid lambdas)"; break;
    case op::jsr: case op::jsr_w: case op::ret: why = "jsr/ret subroutines (pre-Java 6 class files) are not supported"; break;
    case op::wide: why = "wide floating-point loads and stores are not supported"; break;
    default: why = "floating point (float/double) is not implemented in this version"; break;
  }
  Frame at = f;
  at.pc = pc;
  throw UnsupportedError("opcode " + hex(opc) + " (" + opcode_name(opc) + ") in " + f.method->full_name() +
                         " at bytecode offset " + std::to_string(pc) + " [" + frame_description(at) + "]: " + why);
}

[[noreturn]] void unsupported_constant(const Frame& f, uint32_t pc, CpTag tag) {
  throw UnsupportedError(std::string("ldc of a ") + cp_tag_name(tag) + " in " + f.method->full_name() +
                         " at bytecode offset " + std::to_string(pc) +
                         ": only int, long and String constants are implemented in this version");
}

inline int32_t add32(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b)); }
inline int32_t sub32(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b)); }
inline int32_t mul32(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b)); }
inline int64_t add64(int64_t a, int64_t b) { return static_cast<int64_t>(static_cast<uint64_t>(a) + static_cast<uint64_t>(b)); }
inline int64_t sub64(int64_t a, int64_t b) { return static_cast<int64_t>(static_cast<uint64_t>(a) - static_cast<uint64_t>(b)); }
inline int64_t mul64(int64_t a, int64_t b) { return static_cast<int64_t>(static_cast<uint64_t>(a) * static_cast<uint64_t>(b)); }

void check_index(ArrayObject* a, int32_t index) {
  if (static_cast<uint32_t>(index) >= static_cast<uint32_t>(a->length)) {
    throw_java("java/lang/ArrayIndexOutOfBoundsException",
               "Index " + std::to_string(index) + " out of bounds for length " + std::to_string(a->length));
  }
}

ArrayObject* checked_array(Object* ref, int32_t index, const char* action) {
  if (!ref) throw_npe(std::string("Cannot ") + action + " because array is null");
  auto* a = static_cast<ArrayObject*>(ref);
  check_index(a, index);
  return a;
}

// ------------------------------------------------------------ the loop

void execute(Thread& t, size_t stop_depth) {
  Vm& vm = t.vm;
  Frame* f = &t.frames.back();
  const uint8_t* code = f->method->code->code.data();
  Slot* locals = f->locals;
  Slot* sp = f->sp;
  uint32_t pc = f->pc;

#define U1(o) (code[pc + (o)])
#define U2(o) static_cast<uint16_t>((code[pc + (o)] << 8) | code[pc + (o) + 1])
#define S2(o) static_cast<int16_t>(U2(o))
#define S4(o)                                                                                        \
  static_cast<int32_t>((uint32_t{code[pc + (o)]} << 24) | (uint32_t{code[pc + (o) + 1]} << 16) |    \
                       (uint32_t{code[pc + (o) + 2]} << 8) | uint32_t{code[pc + (o) + 3]})
#define PUSHI(v) ((sp++)->i = (v))
#define PUSHJ(v) (sp->j = (v), sp += 2)
#define PUSHA(v) ((sp++)->ref = (v))
#define POPI() ((--sp)->i)
#define POPJ() (sp -= 2, sp->j)
#define POPA() ((--sp)->ref)
#define SYNC() (f->pc = pc, f->sp = sp)
#define BRANCH(cond)    \
  do {                  \
    if (cond) {         \
      pc += S2(1);      \
    } else {            \
      pc += 3;          \
    }                   \
  } while (0)
#define RELOAD()                               \
  do {                                         \
    f = &t.frames.back();                      \
    code = f->method->code->code.data();       \
    locals = f->locals;                        \
    sp = f->sp;                                \
    pc = f->pc;                                \
  } while (0)

  try {
    while (true) {
      const uint8_t opc = code[pc];
      Method* callee = nullptr;
      int ret_slots = 0;
      Slot ret{};

      switch (opc) {
        // ---------------------------------------------------- constants
        case op::nop: pc += 1; break;
        case op::aconst_null: PUSHA(nullptr); pc += 1; break;
        case op::iconst_m1: case op::iconst_0: case op::iconst_1: case op::iconst_2:
        case op::iconst_3: case op::iconst_4: case op::iconst_5:
          PUSHI(static_cast<int32_t>(opc) - op::iconst_0);
          pc += 1;
          break;
        case op::lconst_0: case op::lconst_1:
          PUSHJ(static_cast<int64_t>(opc - op::lconst_0));
          pc += 1;
          break;
        case op::bipush: PUSHI(static_cast<int8_t>(U1(1))); pc += 2; break;
        case op::sipush: PUSHI(S2(1)); pc += 3; break;
        case op::ldc: case op::ldc_w: {
          uint16_t idx = opc == op::ldc ? U1(1) : U2(1);
          Class* cur = f->method->owner;
          CpTag tag = cur->cp().tag(idx);
          if (tag == CpTag::Integer) {
            PUSHI(cur->cp().integer(idx));
          } else if (tag == CpTag::String) {
            void*& cached = cur->cp_cache[idx];
            if (!cached) cached = vm.intern(decode_modified_utf8(cur->cp().string_value(idx)));
            PUSHA(static_cast<Object*>(cached));
          } else {
            unsupported_constant(*f, pc, tag);
          }
          pc += opc == op::ldc ? 2 : 3;
          break;
        }
        case op::ldc2_w: {
          uint16_t idx = U2(1);
          Class* cur = f->method->owner;
          CpTag tag = cur->cp().tag(idx);
          if (tag != CpTag::Long) unsupported_constant(*f, pc, tag);
          PUSHJ(cur->cp().long_value(idx));
          pc += 3;
          break;
        }

        // ---------------------------------------------------- locals
        case op::iload: case op::aload: *sp++ = locals[U1(1)]; pc += 2; break;
        case op::lload: PUSHJ(locals[U1(1)].j); pc += 2; break;
        case op::iload_0: case op::iload_1: case op::iload_2: case op::iload_3:
          *sp++ = locals[opc - op::iload_0];
          pc += 1;
          break;
        case op::lload_0: case op::lload_1: case op::lload_2: case op::lload_3:
          PUSHJ(locals[opc - op::lload_0].j);
          pc += 1;
          break;
        case op::aload_0: case op::aload_1: case op::aload_2: case op::aload_3:
          *sp++ = locals[opc - op::aload_0];
          pc += 1;
          break;
        case op::istore: case op::astore: locals[U1(1)] = *--sp; pc += 2; break;
        case op::lstore: locals[U1(1)].j = POPJ(); pc += 2; break;
        case op::istore_0: case op::istore_1: case op::istore_2: case op::istore_3:
          locals[opc - op::istore_0] = *--sp;
          pc += 1;
          break;
        case op::lstore_0: case op::lstore_1: case op::lstore_2: case op::lstore_3:
          locals[opc - op::lstore_0].j = POPJ();
          pc += 1;
          break;
        case op::astore_0: case op::astore_1: case op::astore_2: case op::astore_3:
          locals[opc - op::astore_0] = *--sp;
          pc += 1;
          break;
        case op::iinc:
          locals[U1(1)].i = add32(locals[U1(1)].i, static_cast<int8_t>(U1(2)));
          pc += 3;
          break;
        case op::wide: {
          uint8_t inner = U1(1);
          uint16_t idx = U2(2);
          switch (inner) {
            case op::iload: case op::aload: *sp++ = locals[idx]; break;
            case op::lload: PUSHJ(locals[idx].j); break;
            case op::istore: case op::astore: locals[idx] = *--sp; break;
            case op::lstore: locals[idx].j = POPJ(); break;
            case op::iinc: locals[idx].i = add32(locals[idx].i, S2(4)); break;
            default: unsupported_opcode(*f, pc, opc);
          }
          pc += inner == op::iinc ? 6 : 4;
          break;
        }

        // ---------------------------------------------------- arrays
        case op::iaload: { int32_t i = POPI(); auto* a = checked_array(POPA(), i, "load from int array"); PUSHI(array_data<int32_t>(a)[i]); pc += 1; break; }
        case op::laload: { int32_t i = POPI(); auto* a = checked_array(POPA(), i, "load from long array"); PUSHJ(array_data<int64_t>(a)[i]); pc += 1; break; }
        case op::aaload: { int32_t i = POPI(); auto* a = checked_array(POPA(), i, "load from object array"); PUSHA(array_data<Object*>(a)[i]); pc += 1; break; }
        case op::baload: {
          int32_t i = POPI();
          auto* a = checked_array(POPA(), i, "load from byte/boolean array");
          PUSHI(a->klass->elem == 'Z' ? array_data<uint8_t>(a)[i] : array_data<int8_t>(a)[i]);
          pc += 1;
          break;
        }
        case op::caload: { int32_t i = POPI(); auto* a = checked_array(POPA(), i, "load from char array"); PUSHI(array_data<uint16_t>(a)[i]); pc += 1; break; }
        case op::saload: { int32_t i = POPI(); auto* a = checked_array(POPA(), i, "load from short array"); PUSHI(array_data<int16_t>(a)[i]); pc += 1; break; }
        case op::iastore: { int32_t v = POPI(); int32_t i = POPI(); auto* a = checked_array(POPA(), i, "store to int array"); array_data<int32_t>(a)[i] = v; pc += 1; break; }
        case op::lastore: { int64_t v = POPJ(); int32_t i = POPI(); auto* a = checked_array(POPA(), i, "store to long array"); array_data<int64_t>(a)[i] = v; pc += 1; break; }
        case op::bastore: {
          int32_t v = POPI();
          int32_t i = POPI();
          auto* a = checked_array(POPA(), i, "store to byte/boolean array");
          array_data<int8_t>(a)[i] = static_cast<int8_t>(a->klass->elem == 'Z' ? (v & 1) : v);
          pc += 1;
          break;
        }
        case op::castore: { int32_t v = POPI(); int32_t i = POPI(); auto* a = checked_array(POPA(), i, "store to char array"); array_data<uint16_t>(a)[i] = static_cast<uint16_t>(v); pc += 1; break; }
        case op::sastore: { int32_t v = POPI(); int32_t i = POPI(); auto* a = checked_array(POPA(), i, "store to short array"); array_data<int16_t>(a)[i] = static_cast<int16_t>(v); pc += 1; break; }
        case op::aastore: {
          Object* v = POPA();
          int32_t i = POPI();
          auto* a = checked_array(POPA(), i, "store to object array");
          if (v && !v->klass->is_assignable_to(a->klass->component)) {
            throw_java("java/lang/ArrayStoreException", v->klass->java_name());
          }
          array_data<Object*>(a)[i] = v;
          pc += 1;
          break;
        }
        case op::arraylength: {
          Object* a = POPA();
          if (!a) throw_npe("Cannot read the array length because array is null");
          PUSHI(static_cast<ArrayObject*>(a)->length);
          pc += 1;
          break;
        }
        case op::newarray: {
          int32_t n = POPI();
          SYNC();
          PUSHA(vm.new_array(array_class_for_newarray(t, U1(1)), n));
          pc += 2;
          break;
        }
        case op::anewarray: {
          int32_t n = POPI();
          SYNC();
          Class* component = resolve_class(t, f->method->owner, U2(1));
          PUSHA(vm.new_array(array_class_of_component(t, component), n));
          pc += 3;
          break;
        }
        case op::multianewarray: {
          int dims = U1(3);
          Class* ac = resolve_class(t, f->method->owner, U2(1));
          sp -= dims;
          int32_t counts[256];
          for (int k = 0; k < dims; ++k) {
            counts[k] = sp[k].i;
            if (counts[k] < 0) throw_java("java/lang/NegativeArraySizeException", std::to_string(counts[k]));
          }
          SYNC();
          PUSHA(new_multi_array(t, ac, counts, dims));
          pc += 4;
          break;
        }

        // ---------------------------------------------------- stack
        case op::pop: sp -= 1; pc += 1; break;
        case op::pop2: sp -= 2; pc += 1; break;
        case op::dup: sp[0] = sp[-1]; sp += 1; pc += 1; break;
        case op::dup_x1: { Slot a = sp[-1], b = sp[-2]; sp[-2] = a; sp[-1] = b; sp[0] = a; sp += 1; pc += 1; break; }
        case op::dup_x2: { Slot a = sp[-1], b = sp[-2], c = sp[-3]; sp[-3] = a; sp[-2] = c; sp[-1] = b; sp[0] = a; sp += 1; pc += 1; break; }
        case op::dup2: sp[0] = sp[-2]; sp[1] = sp[-1]; sp += 2; pc += 1; break;
        case op::dup2_x1: {
          Slot a = sp[-1], b = sp[-2], c = sp[-3];
          sp[-3] = b; sp[-2] = a; sp[-1] = c; sp[0] = b; sp[1] = a;
          sp += 2;
          pc += 1;
          break;
        }
        case op::dup2_x2: {
          Slot a = sp[-1], b = sp[-2], c = sp[-3], d = sp[-4];
          sp[-4] = b; sp[-3] = a; sp[-2] = d; sp[-1] = c; sp[0] = b; sp[1] = a;
          sp += 2;
          pc += 1;
          break;
        }
        case op::swap: std::swap(sp[-1], sp[-2]); pc += 1; break;

        // ---------------------------------------------------- int arithmetic
        case op::iadd: { int32_t b = POPI(); sp[-1].i = add32(sp[-1].i, b); pc += 1; break; }
        case op::isub: { int32_t b = POPI(); sp[-1].i = sub32(sp[-1].i, b); pc += 1; break; }
        case op::imul: { int32_t b = POPI(); sp[-1].i = mul32(sp[-1].i, b); pc += 1; break; }
        case op::idiv: case op::irem: {
          int32_t b = POPI();
          int32_t a = sp[-1].i;
          if (b == 0) throw_java("java/lang/ArithmeticException", "/ by zero");
          if (b == -1) {
            sp[-1].i = opc == op::idiv ? sub32(0, a) : 0;  // avoids INT_MIN / -1 overflow
          } else {
            sp[-1].i = opc == op::idiv ? a / b : a % b;
          }
          pc += 1;
          break;
        }
        case op::ineg: sp[-1].i = sub32(0, sp[-1].i); pc += 1; break;
        case op::ishl: { int32_t s = POPI() & 31; sp[-1].i = static_cast<int32_t>(static_cast<uint32_t>(sp[-1].i) << s); pc += 1; break; }
        case op::ishr: { int32_t s = POPI() & 31; sp[-1].i = sp[-1].i >> s; pc += 1; break; }
        case op::iushr: { int32_t s = POPI() & 31; sp[-1].i = static_cast<int32_t>(static_cast<uint32_t>(sp[-1].i) >> s); pc += 1; break; }
        case op::iand: { int32_t b = POPI(); sp[-1].i &= b; pc += 1; break; }
        case op::ior: { int32_t b = POPI(); sp[-1].i |= b; pc += 1; break; }
        case op::ixor: { int32_t b = POPI(); sp[-1].i ^= b; pc += 1; break; }

        // ---------------------------------------------------- long arithmetic
        case op::ladd: { int64_t b = POPJ(); sp[-2].j = add64(sp[-2].j, b); pc += 1; break; }
        case op::lsub: { int64_t b = POPJ(); sp[-2].j = sub64(sp[-2].j, b); pc += 1; break; }
        case op::lmul: { int64_t b = POPJ(); sp[-2].j = mul64(sp[-2].j, b); pc += 1; break; }
        case op::ldiv: case op::lrem: {
          int64_t b = POPJ();
          int64_t a = sp[-2].j;
          if (b == 0) throw_java("java/lang/ArithmeticException", "/ by zero");
          if (b == -1) {
            sp[-2].j = opc == op::ldiv ? sub64(0, a) : 0;
          } else {
            sp[-2].j = opc == op::ldiv ? a / b : a % b;
          }
          pc += 1;
          break;
        }
        case op::lneg: sp[-2].j = sub64(0, sp[-2].j); pc += 1; break;
        case op::lshl: { int32_t s = POPI() & 63; sp[-2].j = static_cast<int64_t>(static_cast<uint64_t>(sp[-2].j) << s); pc += 1; break; }
        case op::lshr: { int32_t s = POPI() & 63; sp[-2].j = sp[-2].j >> s; pc += 1; break; }
        case op::lushr: { int32_t s = POPI() & 63; sp[-2].j = static_cast<int64_t>(static_cast<uint64_t>(sp[-2].j) >> s); pc += 1; break; }
        case op::land: { int64_t b = POPJ(); sp[-2].j &= b; pc += 1; break; }
        case op::lor: { int64_t b = POPJ(); sp[-2].j |= b; pc += 1; break; }
        case op::lxor: { int64_t b = POPJ(); sp[-2].j ^= b; pc += 1; break; }
        case op::lcmp: {
          int64_t b = POPJ();
          int64_t a = POPJ();
          PUSHI(a < b ? -1 : (a == b ? 0 : 1));
          pc += 1;
          break;
        }

        // ---------------------------------------------------- conversions
        case op::i2l: { int32_t v = POPI(); PUSHJ(v); pc += 1; break; }
        case op::l2i: { int64_t v = POPJ(); PUSHI(static_cast<int32_t>(v)); pc += 1; break; }
        case op::i2b: sp[-1].i = static_cast<int8_t>(sp[-1].i); pc += 1; break;
        case op::i2c: sp[-1].i = static_cast<uint16_t>(sp[-1].i); pc += 1; break;
        case op::i2s: sp[-1].i = static_cast<int16_t>(sp[-1].i); pc += 1; break;

        // ---------------------------------------------------- branches
        case op::ifeq: { int32_t v = POPI(); BRANCH(v == 0); break; }
        case op::ifne: { int32_t v = POPI(); BRANCH(v != 0); break; }
        case op::iflt: { int32_t v = POPI(); BRANCH(v < 0); break; }
        case op::ifge: { int32_t v = POPI(); BRANCH(v >= 0); break; }
        case op::ifgt: { int32_t v = POPI(); BRANCH(v > 0); break; }
        case op::ifle: { int32_t v = POPI(); BRANCH(v <= 0); break; }
        case op::if_icmpeq: { int32_t b = POPI(), a = POPI(); BRANCH(a == b); break; }
        case op::if_icmpne: { int32_t b = POPI(), a = POPI(); BRANCH(a != b); break; }
        case op::if_icmplt: { int32_t b = POPI(), a = POPI(); BRANCH(a < b); break; }
        case op::if_icmpge: { int32_t b = POPI(), a = POPI(); BRANCH(a >= b); break; }
        case op::if_icmpgt: { int32_t b = POPI(), a = POPI(); BRANCH(a > b); break; }
        case op::if_icmple: { int32_t b = POPI(), a = POPI(); BRANCH(a <= b); break; }
        case op::if_acmpeq: { Object* b = POPA(); Object* a = POPA(); BRANCH(a == b); break; }
        case op::if_acmpne: { Object* b = POPA(); Object* a = POPA(); BRANCH(a != b); break; }
        case op::ifnull: { Object* a = POPA(); BRANCH(a == nullptr); break; }
        case op::ifnonnull: { Object* a = POPA(); BRANCH(a != nullptr); break; }
        case op::goto_: pc += S2(1); break;
        case op::goto_w: pc += S4(1); break;
        case op::tableswitch: {
          int32_t key = POPI();
          uint32_t base = (pc + 4) & ~3u;
          int32_t low = S4(base - pc + 4);
          int32_t high = S4(base - pc + 8);
          int64_t off = int64_t{key} - low;
          if (key < low || key > high) {
            pc += S4(base - pc);
          } else {
            pc += S4(base - pc + 12 + 4 * static_cast<uint32_t>(off));
          }
          break;
        }
        case op::lookupswitch: {
          int32_t key = POPI();
          uint32_t base = (pc + 4) & ~3u;
          int32_t npairs = S4(base - pc + 4);
          int32_t lo = 0, hi = npairs - 1;
          int32_t target = S4(base - pc);  // default
          while (lo <= hi) {  // keys are sorted (checked by the parser)
            int32_t mid = lo + (hi - lo) / 2;
            uint32_t at = base - pc + 8 + 8 * static_cast<uint32_t>(mid);
            int32_t k = S4(at);
            if (k == key) {
              target = S4(at + 4);
              break;
            }
            if (k < key) lo = mid + 1; else hi = mid - 1;
          }
          pc += target;
          break;
        }

        // ---------------------------------------------------- returns
        case op::ireturn: case op::areturn: ret = sp[-1]; ret_slots = 1; goto do_return;
        case op::lreturn: ret = sp[-2]; ret_slots = 2; goto do_return;
        case op::return_: ret_slots = 0; goto do_return;

        // ---------------------------------------------------- fields
        case op::getstatic: case op::putstatic: {
          SYNC();
          Field* fld = resolve_field(t, f->method->owner, U2(1), true);
          Class* owner = fld->owner;
          if (owner->state != InitState::Initialized) {
            initialize_class(t, owner);
          }
          Slot& s = owner->statics[fld->offset];
          char type = fld->type();
          if (opc == op::getstatic) {
            if (type == 'J' || type == 'D') PUSHJ(s.j); else *sp++ = s;
          } else if (type == 'J' || type == 'D') {
            s.j = POPJ();
          } else if (type == 'L' || type == '[') {
            s = slot_ref(POPA());
          } else {
            int32_t v = POPI();
            switch (type) {
              case 'Z': v &= 1; break;
              case 'B': v = static_cast<int8_t>(v); break;
              case 'C': v = static_cast<uint16_t>(v); break;
              case 'S': v = static_cast<int16_t>(v); break;
              default: break;
            }
            s = slot_i(v);
          }
          pc += 3;
          break;
        }
        case op::getfield: {
          Field* fld = static_cast<Field*>(f->method->owner->cp_cache[U2(1)]);
          if (!fld) {
            SYNC();
            fld = resolve_field(t, f->method->owner, U2(1), false);
          }
          Object* o = POPA();
          if (!o) throw_npe("Cannot read field \"" + fld->name + "\" because value is null");
          switch (fld->type()) {
            case 'Z': PUSHI(load<uint8_t>(o, fld->offset)); break;
            case 'B': PUSHI(load<int8_t>(o, fld->offset)); break;
            case 'C': PUSHI(load<uint16_t>(o, fld->offset)); break;
            case 'S': PUSHI(load<int16_t>(o, fld->offset)); break;
            case 'I': case 'F': PUSHI(load<int32_t>(o, fld->offset)); break;
            case 'J': case 'D': PUSHJ(load<int64_t>(o, fld->offset)); break;
            default: PUSHA(load<Object*>(o, fld->offset)); break;
          }
          pc += 3;
          break;
        }
        case op::putfield: {
          Field* fld = static_cast<Field*>(f->method->owner->cp_cache[U2(1)]);
          if (!fld) {
            SYNC();
            fld = resolve_field(t, f->method->owner, U2(1), false);
          }
          char type = fld->type();
          Slot v;
          v.raw = 0;
          if (type == 'J' || type == 'D') v.j = POPJ(); else v = *--sp;
          Object* o = POPA();
          if (!o) throw_npe("Cannot assign field \"" + fld->name + "\" because value is null");
          switch (type) {
            case 'Z': store<uint8_t>(o, fld->offset, static_cast<uint8_t>(v.i & 1)); break;
            case 'B': store<int8_t>(o, fld->offset, static_cast<int8_t>(v.i)); break;
            case 'C': store<uint16_t>(o, fld->offset, static_cast<uint16_t>(v.i)); break;
            case 'S': store<int16_t>(o, fld->offset, static_cast<int16_t>(v.i)); break;
            case 'I': case 'F': store<int32_t>(o, fld->offset, v.i); break;
            case 'J': case 'D': store<int64_t>(o, fld->offset, v.j); break;
            default: store<Object*>(o, fld->offset, v.ref); break;
          }
          pc += 3;
          break;
        }

        // ---------------------------------------------------- invocation
        case op::invokestatic: {
          SYNC();
          callee = resolve_method(t, f->method->owner, U2(1), InvokeKind::Static);
          if (callee->owner->state != InitState::Initialized) initialize_class(t, callee->owner);
          goto do_invoke;
        }
        case op::invokespecial: {
          SYNC();
          Class* cur = f->method->owner;
          Method* resolved = resolve_method(t, cur, U2(1), InvokeKind::Special);
          callee = resolved;
          // invokespecial of a superclass method (super.m()): select from
          // the current class's superclass, as ACC_SUPER requires.
          if (resolved->name != "<init>" && !resolved->is_private() && !resolved->owner->is_interface() &&
              cur->super && cur != resolved->owner && cur->is_subclass_of(resolved->owner)) {
            callee = cur->super->select_virtual(resolved->name, resolved->descriptor);
            if (!callee) throw_java("java/lang/AbstractMethodError", resolved->full_name());
          }
          if (!sp[-callee->arg_slots].ref) throw_npe("Cannot invoke \"" + resolved->owner->java_name() + "." + resolved->name + "()\" because value is null");
          goto do_invoke;
        }
        case op::invokevirtual: case op::invokeinterface: {
          SYNC();
          Method* resolved = static_cast<Method*>(f->method->owner->cp_cache[U2(1)]);
          if (!resolved) {
            resolved = resolve_method(t, f->method->owner, U2(1),
                                      opc == op::invokevirtual ? InvokeKind::Virtual : InvokeKind::Interface);
          }
          Object* receiver = sp[-resolved->arg_slots].ref;
          if (!receiver) {
            throw_npe("Cannot invoke \"" + resolved->owner->java_name() + "." + resolved->name +
                      "()\" because value is null");
          }
          if (resolved->is_private()) {
            callee = resolved;
          } else {
            if (opc == op::invokeinterface && !receiver->klass->is_assignable_to(resolved->owner)) {
              throw_java("java/lang/IncompatibleClassChangeError",
                         "Class " + receiver->klass->java_name() + " does not implement the requested interface " +
                             resolved->owner->java_name());
            }
            callee = select_method(receiver->klass, resolved);
          }
          goto do_invoke;
        }
        case op::invokedynamic:
          unsupported_opcode(*f, pc, opc);

        // ---------------------------------------------------- objects
        case op::new_: {
          SYNC();
          Class* c = resolve_class(t, f->method->owner, U2(1));
          if (c->is_interface() || c->is_abstract()) throw_java("java/lang/InstantiationError", c->java_name());
          if (c->state != InitState::Initialized) initialize_class(t, c);
          PUSHA(vm.new_object(c));
          pc += 3;
          break;
        }
        case op::checkcast: {
          Object* o = sp[-1].ref;
          if (o) {
            SYNC();
            Class* target = resolve_class(t, f->method->owner, U2(1));
            if (!o->klass->is_assignable_to(target)) {
              throw_java("java/lang/ClassCastException", "class " + o->klass->java_name() +
                                                             " cannot be cast to class " + target->java_name());
            }
          }
          pc += 3;
          break;
        }
        case op::instanceof: {
          Object* o = POPA();
          int32_t result = 0;
          if (o) {
            SYNC();
            result = o->klass->is_assignable_to(resolve_class(t, f->method->owner, U2(1))) ? 1 : 0;
          }
          PUSHI(result);
          pc += 3;
          break;
        }
        case op::monitorenter: case op::monitorexit: {
          // Single-threaded: monitors only need the null check.
          Object* o = POPA();
          if (!o) throw_npe("Cannot enter synchronized block because value is null");
          pc += 1;
          break;
        }

        default:
          unsupported_opcode(*f, pc, opc);
      }
      continue;

    do_invoke: {
      Slot* args = sp - callee->arg_slots;
      if (callee->is_native()) {
        NativeFn fn = vm.native_for(*callee);
        Slot result;
        result.raw = 0;
        fn(t, args, &result);
        sp = args;
        char rt = callee->return_type();
        if (rt == 'J' || rt == 'D') {
          PUSHJ(result.j);
        } else if (rt != 'V') {
          *sp++ = result;
        }
        pc += opc == op::invokeinterface ? 5 : 3;
        continue;
      }
      if (callee->is_abstract()) throw_java("java/lang/AbstractMethodError", callee->full_name());
      f->pc = pc;
      f->sp = args;
      push_frame(t, callee, args);
      RELOAD();
      continue;
    }

    do_return: {
      Slot* dst = f->locals;
      t.frames.pop_back();
      if (ret_slots == 2) {
        dst->j = ret.j;
      } else if (ret_slots == 1) {
        *dst = ret;
      }
      if (t.frames.size() == stop_depth) return;
      RELOAD();
      sp = dst + ret_slots;
      pc += code[pc] == op::invokeinterface ? 5 : 3;
      continue;
    }
    }
  } catch (JavaException& e) {
    t.frames.back().pc = pc;
    on_exception(t, e, stop_depth);
    t.frames.resize(stop_depth);
    throw;
  }

#undef U1
#undef U2
#undef S2
#undef S4
#undef PUSHI
#undef PUSHJ
#undef PUSHA
#undef POPI
#undef POPJ
#undef POPA
#undef SYNC
#undef BRANCH
#undef RELOAD
}

}  // namespace

// ------------------------------------------------------------ entry points

Slot invoke_method(Thread& t, Method* m, const Slot* args) {
  Slot* base = t.top();
  if (base + m->arg_slots + 2 > t.stack_end) throw_java("java/lang/StackOverflowError", "");
  std::copy(args, args + m->arg_slots, base);
  if (m->is_native()) {
    Slot result;
    result.raw = 0;
    t.vm.native_for(*m)(t, base, &result);
    return result;
  }
  if (m->is_abstract()) throw_java("java/lang/AbstractMethodError", m->full_name());
  size_t depth = t.frames.size();
  push_frame(t, m, base);
  execute(t, depth);
  return base[0];
}

void initialize_class(Thread& t, Class* c) {
  if (c->state == InitState::Initialized || c->state == InitState::Initializing) return;
  if (c->state == InitState::Erroneous) {
    throw_java("java/lang/NoClassDefFoundError", "Could not initialize class " + c->java_name());
  }
  c->state = InitState::Initializing;
  try {
    if (!c->is_interface() && c->super && c->super->state != InitState::Initialized) {
      initialize_class(t, c->super);
    }
    for (Field& fld : c->fields) {
      if (!fld.is_static() || fld.constant_value == 0) continue;
      const ConstantPool& cp = c->cp();
      Slot& s = c->statics[fld.offset];
      switch (cp.tag(fld.constant_value)) {
        case CpTag::Integer: s = slot_i(cp.integer(fld.constant_value)); break;
        case CpTag::Long: s = slot_j(cp.long_value(fld.constant_value)); break;
        case CpTag::String: s = slot_ref(t.vm.intern(decode_modified_utf8(cp.string_value(fld.constant_value)))); break;
        default:
          throw UnsupportedError("float/double constant field " + c->java_name() + "." + fld.name +
                                 ": floating point is not implemented in this version");
      }
    }
    if (Method* clinit = c->declared_method("<clinit>", "()V")) invoke_method(t, clinit, nullptr);
  } catch (JavaException& e) {
    c->state = InitState::Erroneous;
    if (is_kind_of(e.class_name(), "java/lang/Error")) throw;
    JavaException wrapped("java/lang/ExceptionInInitializerError", "");
    wrapped.cause = std::make_shared<JavaException>(e);
    throw wrapped;
  }
  c->state = InitState::Initialized;
}

namespace {

void print_uncaught(Vm& vm, const JavaException& e) {
  std::string text = "Exception in thread \"main\" " + e.java_string() + "\n";
  for (const std::string& line : e.stack_trace) text += "\tat " + line + "\n";
  for (const JavaException* c = e.cause.get(); c; c = c->cause.get()) {
    text += "Caused by: " + c->java_string() + "\n";
    for (const std::string& line : c->stack_trace) text += "\tat " + line + "\n";
  }
  vm.write(2, text);
}

}  // namespace

int run_main(Vm& vm, const std::string& main_class, const std::vector<std::string>& args) {
  register_builtin_natives(vm);
  Thread t(vm, vm.options().stack_slots, vm.options().stack_slots / 8);
  try {
    Class* c = nullptr;
    try {
      c = vm.load_class(main_class);
    } catch (const JavaException& e) {
      std::string text = "Error: Could not find or load main class " + main_class + "\n";
      std::string dotted = main_class;
      std::replace(dotted.begin(), dotted.end(), '/', '.');
      if (e.class_name() == "java/lang/NoClassDefFoundError" && e.message() == main_class) {
        text = "Error: Could not find or load main class " + dotted + "\nCaused by: java.lang.ClassNotFoundException: " + dotted + "\n";
      } else {
        text += "Caused by: " + e.java_string() + "\n";
      }
      vm.write(2, text);
      return 1;
    }
    Method* main = c->declared_method("main", "([Ljava/lang/String;)V");
    if (!main || !main->is_static() || !(main->access & acc::kPublic)) {
      vm.write(2, "Error: Main method not found in class " + c->java_name() +
                      ", please define the main method as:\n   public static void main(String[] args)\n");
      return 1;
    }
    ArrayObject* argv = vm.new_array(vm.load_class("[Ljava/lang/String;"), static_cast<int32_t>(args.size()));
    for (size_t i = 0; i < args.size(); ++i) array_data<Object*>(argv)[i] = vm.new_string_utf8(args[i]);
    initialize_class(t, c);
    Slot a = slot_ref(argv);
    invoke_method(t, main, &a);
  } catch (const ExitRequest& exit) {
    vm.flush();
    return exit.status;
  } catch (const JavaException& e) {
    print_uncaught(vm, e);
    return 1;
  }
  vm.flush();
  return 0;
}

}  // namespace minijvm
