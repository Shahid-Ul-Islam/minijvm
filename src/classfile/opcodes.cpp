#include "classfile/opcodes.h"

#include <array>

#include "util/error.h"

namespace minijvm {
namespace {

struct OpInfo {
  const char* name = nullptr;
  uint8_t length = 0;
};

constexpr std::array<OpInfo, 256> make_table() {
  std::array<OpInfo, 256> t{};
#define MINIJVM_OP_ROW(n, code, len) t[code] = OpInfo{#n, len};
  MINIJVM_OPCODES(MINIJVM_OP_ROW)
#undef MINIJVM_OP_ROW
  return t;
}

constexpr std::array<OpInfo, 256> kTable = make_table();

int32_t read_s4(std::span<const uint8_t> code, uint32_t at) {
  uint32_t v = (uint32_t{code[at]} << 24) | (uint32_t{code[at + 1]} << 16) |
               (uint32_t{code[at + 2]} << 8) | uint32_t{code[at + 3]};
  return static_cast<int32_t>(v);
}

}  // namespace

std::string opcode_name(uint8_t opcode) {
  const char* n = kTable[opcode].name;
  if (n == nullptr) return "<invalid " + hex(opcode) + ">";
  std::string s = n;
  if (!s.empty() && s.back() == '_') s.pop_back();  // goto_, return_, new_
  return s;
}

uint32_t instruction_length(std::span<const uint8_t> code, uint32_t pc) {
  const uint64_t size = code.size();
  if (pc >= size) return 0;
  uint8_t opcode = code[pc];
  if (kTable[opcode].name == nullptr) return 0;
  uint64_t len = kTable[opcode].length;
  if (opcode == op::tableswitch || opcode == op::lookupswitch) {
    uint64_t base = (pc + 4) & ~uint64_t{3};  // first byte after padding
    if (base + (opcode == op::tableswitch ? 12 : 8) > size) return 0;
    if (opcode == op::tableswitch) {
      int64_t low = read_s4(code, static_cast<uint32_t>(base + 4));
      int64_t high = read_s4(code, static_cast<uint32_t>(base + 8));
      if (low > high) return 0;
      len = base + 12 + 4 * static_cast<uint64_t>(high - low + 1) - pc;
    } else {
      int32_t npairs = read_s4(code, static_cast<uint32_t>(base + 4));
      if (npairs < 0) return 0;
      len = base + 8 + 8 * static_cast<uint64_t>(npairs) - pc;
    }
  } else if (opcode == op::wide) {
    if (pc + 1 >= size) return 0;
    uint8_t inner = code[pc + 1];
    if (inner == op::iinc) {
      len = 6;
    } else if ((inner >= op::iload && inner <= op::aload) ||
               (inner >= op::istore && inner <= op::astore) || inner == op::ret) {
      len = 4;
    } else {
      return 0;
    }
  }
  if (pc + len > size) return 0;
  return static_cast<uint32_t>(len);
}

}  // namespace minijvm
