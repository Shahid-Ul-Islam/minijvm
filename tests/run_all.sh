#!/bin/sh
# POSIX sh (runs under dash, bash and zsh's sh). Builds minijvm and runs every test suite: doctest unit tests, the
# hand-written programs and generated programs (differential against java).
# With --asan, also builds with AddressSanitizer + UndefinedBehaviorSanitizer
# in build-asan/ and runs all suites against that build.
#
#   tests/run_all.sh                 # release build, 300 generated programs
#   tests/run_all.sh --asan          # plus the sanitizer build
#   GENERATE=1000 tests/run_all.sh   # more generated programs
set -eu

cd "$(dirname "$0")/.."
GENERATE=${GENERATE:-300}
SEED=${SEED:-1}
ASAN=0
for arg in "$@"; do
  case "$arg" in
    --asan) ASAN=1 ;;
    *) echo "usage: $0 [--asan]" >&2; exit 2 ;;
  esac
done

if [ -z "${JAVA_HOME:-}" ] && [ -x "$HOME/.local/jdk-21/bin/javac" ]; then
  JAVA_HOME="$HOME/.local/jdk-21"
fi
# Otherwise CMake and difftest.py find javac on PATH (e.g. a distro JDK).
if [ -n "${JAVA_HOME:-}" ]; then export JAVA_HOME; fi
JOBS=${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}

run_suites() {
  dir=$1
  echo "== $dir: unit tests"
  "$dir/minijvm_tests"
  echo "== $dir: hand-written programs"
  python3 tests/difftest.py --minijvm "$dir/minijvm" tests/programs
  echo "== $dir: $GENERATE generated programs (seed $SEED)"
  python3 tests/difftest.py --minijvm "$dir/minijvm" --generate "$GENERATE" --seed "$SEED"
}

cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo >/dev/null
cmake --build build -j "$JOBS"
run_suites build

if [ "$ASAN" = 1 ]; then
  cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DMINIJVM_SANITIZE=ON >/dev/null
  cmake --build build-asan -j "$JOBS"
  # Exported, not prefixed to the call: dash does not reliably pass
  # assignments before a function call on to the commands it runs.
  # On Linux, ASan also runs LeakSanitizer at exit (not on macOS).
  UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1
  export UBSAN_OPTIONS
  run_suites build-asan
fi
echo "== all suites passed"
