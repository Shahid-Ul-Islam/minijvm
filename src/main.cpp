// minijvm command line: minijvm [options] -cp <dirs> <MainClass> [args...]
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "interp/interpreter.h"
#include "runtime/vm.h"
#include "util/error.h"

namespace {

constexpr int kExitUsage = 2;      // bad command line
constexpr int kExitVmError = 2;    // minijvm cannot run this program

void usage(FILE* out) {
  std::fprintf(out,
               "usage: minijvm [options] -cp <dir>[:<dir>...] <MainClass> [args...]\n"
               "\n"
               "options:\n"
               "  -cp, -classpath, --class-path <dirs>   directories holding .class files\n"
               "  -Xmx<size>                             heap limit, e.g. -Xmx64m (default 512m)\n"
               "  -Xss<slots>                            stack size in 8-byte slots (default 1048576)\n"
               "  --minilib <dir>                        minilib classes (default: build directory;\n"
               "                                         also settable with MINIJVM_MINILIB)\n"
               "  -h, --help                             show this help\n"
               "\n"
               "exit status: the program's (0, or System.exit), 1 for an uncaught Java exception,\n"
               "2 when minijvm cannot run the program (bad options or an unsupported feature)\n");
}

std::vector<std::string> split_path(const std::string& s) {
  std::vector<std::string> out;
  size_t start = 0;
  while (start <= s.size()) {
    size_t end = s.find(':', start);
    if (end == std::string::npos) end = s.size();
    if (end > start) out.push_back(s.substr(start, end - start));
    start = end + 1;
  }
  return out;
}

}  // namespace

int main(int argc, char** argv) {
  minijvm::VmOptions options;
  if (const char* env = std::getenv("MINIJVM_MINILIB")) options.minilib_dir = env;
  std::string main_class;
  std::vector<std::string> program_args;
  bool classpath_given = false;

  int i = 1;
  for (; i < argc; ++i) {
    std::string a = argv[i];
    auto value = [&](const char* flag) -> std::string {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "minijvm: %s needs an argument\n", flag);
        std::exit(kExitUsage);
      }
      return argv[++i];
    };
    if (a == "-cp" || a == "-classpath" || a == "--class-path") {
      for (auto& d : split_path(value(a.c_str()))) options.classpath.push_back(d);
      classpath_given = true;
    } else if (a.starts_with("-Xmx")) {
      size_t n = minijvm::Heap::parse_size(a.substr(4));
      if (n == 0) {
        std::fprintf(stderr, "minijvm: invalid heap size '%s'\n", a.c_str() + 4);
        return kExitUsage;
      }
      options.heap_limit = n;
    } else if (a.starts_with("-Xss")) {
      size_t n = minijvm::Heap::parse_size(a.substr(4));
      if (n < 1024) {
        std::fprintf(stderr, "minijvm: invalid stack size '%s' (at least 1024 slots)\n", a.c_str() + 4);
        return kExitUsage;
      }
      options.stack_slots = n;
    } else if (a == "--minilib") {
      options.minilib_dir = value("--minilib");
    } else if (a == "-h" || a == "--help") {
      usage(stdout);
      return 0;
    } else if (!a.empty() && a[0] == '-') {
      std::fprintf(stderr, "minijvm: unknown option '%s'\n", a.c_str());
      usage(stderr);
      return kExitUsage;
    } else {
      main_class = a;
      ++i;
      break;
    }
  }
  for (; i < argc; ++i) program_args.push_back(argv[i]);
  if (main_class.empty()) {
    usage(stderr);
    return kExitUsage;
  }
  if (!classpath_given) options.classpath.push_back(".");
  std::replace(main_class.begin(), main_class.end(), '.', '/');

  try {
    minijvm::Vm vm(options);
    return minijvm::run_main(vm, main_class, program_args);
  } catch (const minijvm::VmError& e) {
    std::fflush(stdout);
    std::fprintf(stderr, "minijvm: %s\n", e.what());
    return kExitVmError;
  }
}
