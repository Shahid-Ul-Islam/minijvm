#!/usr/bin/env python3
"""Differential tester for minijvm.

Compiles each Java program with the real javac (--release 21
-XDstringConcat=inline), runs it with both the real java and minijvm, and
fails if stdout or the exit code differ. Each file is one program whose main
class is the file's stem.

    tests/difftest.py tests/programs
    tests/difftest.py --minijvm build-asan/minijvm --jobs 4 some/dir Foo.java
    tests/difftest.py --generate 300 --seed 1      # random programs from genprog.py

Standard library only.
"""

import argparse
import concurrent.futures
import difflib
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent


def find_java_home(explicit):
    home = None
    candidates = [explicit, os.environ.get("JAVA_HOME"), str(Path.home() / ".local" / "jdk-21")]
    for c in candidates:
        if c and (Path(c) / "bin" / "javac").exists():
            home = Path(c)
            break
    else:
        # e.g. /usr/bin/javac -> /etc/alternatives/javac -> /usr/lib/jvm/<jdk>/bin/javac
        javac = shutil.which("javac")
        if javac:
            home = Path(javac).resolve().parent.parent
    if home is None:
        sys.exit("difftest: no JDK found (set JAVA_HOME or pass --java-home)")
    major = jdk_major(home)
    if major is not None and major < 21:
        sys.exit(f"difftest: {home} is JDK {major}; JDK 21 or newer is needed (set JAVA_HOME or pass --java-home)")
    return home


def jdk_major(home):
    """The JDK's feature version from its release file, or None if unknown."""
    try:
        for line in (home / "release").read_text(encoding="utf-8", errors="replace").splitlines():
            if line.startswith("JAVA_VERSION="):
                version = line.split("=", 1)[1].strip().strip('"')
                return int(version.split(".")[0].split("-")[0].split("+")[0])
    except (OSError, ValueError):
        pass
    return None


def collect(paths):
    files = []
    for p in map(Path, paths):
        if p.is_dir():
            files.extend(sorted(p.rglob("*.java")))
        elif p.suffix == ".java":
            files.append(p)
        else:
            sys.exit(f"difftest: not a .java file or directory: {p}")
    stems = {}
    for f in files:
        if f.stem in stems:
            sys.exit(f"difftest: two programs named {f.stem}: {stems[f.stem]} and {f}")
        stems[f.stem] = f
    return files


def compile_all(java_home, files, work):
    tools = work / "tools"
    tools.mkdir(parents=True, exist_ok=True)
    helper = REPO / "tests" / "tools" / "BatchCompile.java"
    subprocess.run([str(java_home / "bin" / "javac"), "-d", str(tools), str(helper)], check=True)
    classes = work / "classes"
    proc = subprocess.run(
        [str(java_home / "bin" / "java"), "-Dstdout.encoding=UTF-8", "-Dstderr.encoding=UTF-8",
         "-cp", str(tools), "BatchCompile", str(classes)] + [str(f) for f in files],
        capture_output=True, encoding="utf-8", errors="replace")
    failed = {}
    current = None
    for line in proc.stdout.splitlines():
        if line.startswith("FAIL "):
            current = Path(line[5:]).stem
            failed[current] = ""
        elif current:
            failed[current] += line + "\n"
    if proc.returncode != 0 and not failed:
        sys.exit("difftest: BatchCompile failed:\n" + proc.stdout + proc.stderr)
    return classes, failed


def run(cmd, timeout):
    start = time.monotonic()
    try:
        p = subprocess.run(cmd, capture_output=True, timeout=timeout)
        return p.returncode, p.stdout, p.stderr, time.monotonic() - start
    except subprocess.TimeoutExpired as e:
        return "timeout", e.stdout or b"", e.stderr or b"", timeout


def check(name, classdir, java_home, minijvm, minijvm_args, timeout):
    # minijvm always writes UTF-8; make java do the same whatever the locale.
    java_cmd = [str(java_home / "bin" / "java"), "-XX:TieredStopAtLevel=1", "-XX:+UseSerialGC", "-Dstdout.encoding=UTF-8",
                "-cp", str(classdir), name]
    mini_cmd = [str(minijvm)] + minijvm_args + ["-cp", str(classdir), name]
    jcode, jout, jerr, _ = run(java_cmd, timeout)
    mcode, mout, merr, mtime = run(mini_cmd, timeout)
    problems = []
    if jcode == "timeout":
        problems.append("java timed out")
    if mcode != jcode:
        problems.append(f"exit code: java {jcode}, minijvm {mcode}")
    if mout != jout:
        diff = difflib.unified_diff(jout.decode("utf-8", "replace").splitlines(),
                                    mout.decode("utf-8", "replace").splitlines(),
                                    "java", "minijvm", lineterm="", n=2)
        problems.append("stdout differs:\n" + "\n".join(list(diff)[:30]))
    if problems and merr:
        tail = merr.decode("utf-8", "replace").strip().splitlines()[-6:]
        problems.append("minijvm stderr:\n" + "\n".join("  " + l for l in tail))
    return name, problems, mtime, len(jout)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("paths", nargs="*", help=".java files or directories")
    ap.add_argument("--generate", type=int, default=0, metavar="N", help="also test N programs from tests/genprog.py")
    ap.add_argument("--seed", type=int, default=1, help="first seed for --generate")
    ap.add_argument("--minijvm", default=str(REPO / "build" / "minijvm"))
    ap.add_argument("--minijvm-arg", action="append", default=[], help="extra argument for minijvm (repeatable)")
    ap.add_argument("--java-home")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--timeout", type=float, default=60.0)
    ap.add_argument("--work", help="working directory (default: a temporary one, deleted afterwards)")
    ap.add_argument("-v", "--verbose", action="store_true", help="print every program's result")
    args = ap.parse_args()

    java_home = find_java_home(args.java_home)
    minijvm = Path(args.minijvm).resolve()
    if not minijvm.exists():
        sys.exit(f"difftest: {minijvm} not found (build first)")
    work_ctx = tempfile.TemporaryDirectory(prefix="difftest-") if not args.work else None
    work = Path(args.work) if args.work else Path(work_ctx.name)
    paths = list(args.paths)
    if args.generate:
        gen_dir = work / "generated"
        subprocess.run([sys.executable, str(REPO / "tests" / "genprog.py"), "--seed", str(args.seed),
                        "--count", str(args.generate), "--out", str(gen_dir)], check=True, stdout=subprocess.DEVNULL)
        paths.append(str(gen_dir))
    files = collect(paths)
    if not files:
        sys.exit("difftest: no programs found")
    try:
        t0 = time.monotonic()
        classes, compile_failures = compile_all(java_home, files, work)
        t1 = time.monotonic()
        results = []
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
            futures = [pool.submit(check, f.stem, classes / f.stem, java_home, minijvm, args.minijvm_arg, args.timeout)
                       for f in files if f.stem not in compile_failures]
            for fut in concurrent.futures.as_completed(futures):
                results.append(fut.result())
        t2 = time.monotonic()
    finally:
        if work_ctx:
            work_ctx.cleanup()

    failed = 0
    for name, diag in sorted(compile_failures.items()):
        failed += 1
        print(f"FAIL {name}: does not compile\n{diag}")
    for name, problems, mtime, nbytes in sorted(results):
        if problems:
            failed += 1
            print(f"FAIL {name}")
            for p in problems:
                print("  " + p.replace("\n", "\n  "))
        elif args.verbose:
            print(f"ok   {name}  ({nbytes} bytes of output, minijvm {mtime:.2f}s)")
    total = len(files)
    print(f"difftest: {total - failed}/{total} programs match java "
          f"(compile {t1 - t0:.1f}s, run {t2 - t1:.1f}s, {args.jobs} jobs)")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
