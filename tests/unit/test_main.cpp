#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest.h>

#include "util/error.h"

TEST_CASE("hex formatting") {
  CHECK(minijvm::hex(0xca) == "0xca");
  CHECK(minijvm::hex(0x5, 4) == "0x0005");
}
