#include "util/error.h"

#include <cstdio>

namespace minijvm {

std::string hex(unsigned value, int width) {
  char buf[16];
  std::snprintf(buf, sizeof buf, "0x%0*x", width, value);
  return buf;
}

}  // namespace minijvm
