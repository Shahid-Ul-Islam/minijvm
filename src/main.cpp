#include <cstdio>

int main(int argc, char** argv) {
  (void)argv;
  if (argc < 2) {
    std::fprintf(stderr, "usage: minijvm -cp <dir> <MainClass>\n");
    return 2;
  }
  std::fprintf(stderr, "minijvm: not implemented yet\n");
  return 2;
}
