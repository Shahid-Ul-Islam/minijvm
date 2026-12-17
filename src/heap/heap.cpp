#include "heap/heap.h"

#include <sys/mman.h>

#include <cctype>
#include <new>

#include "util/error.h"

namespace minijvm {

Heap::Heap(size_t limit_bytes) : limit_(limit_bytes) {
  if (limit_ < 4096) limit_ = 4096;
  limit_ = (limit_ + kObjectAlignment - 1) & ~(kObjectAlignment - 1);
  // Reserve the whole region; the OS commits zeroed pages as they are touched.
  // MAP_NORESERVE lets Linux's default overcommit heuristic accept an -Xmx
  // larger than RAM + swap (strict mode, vm.overcommit_memory=2, ignores it
  // and charges the whole reservation). macOS never charges untouched pages.
  int flags = MAP_PRIVATE | MAP_ANONYMOUS;
#ifdef MAP_NORESERVE
  flags |= MAP_NORESERVE;
#endif
  void* p = mmap(nullptr, limit_, PROT_READ | PROT_WRITE, flags, -1, 0);
  if (p == MAP_FAILED) {
    throw VmError("cannot reserve " + std::to_string(limit_) + " bytes for the heap");
  }
  base_ = static_cast<std::byte*>(p);
}

Heap::~Heap() {
  if (base_) munmap(base_, limit_);
}

Object* Heap::allocate(size_t bytes, Class* klass) {
  if (bytes < kObjectHeaderSize) bytes = kObjectHeaderSize;
  if (bytes > limit_) return nullptr;
  size_t size = (bytes + kObjectAlignment - 1) & ~(kObjectAlignment - 1);
  if (size > limit_ - top_) return nullptr;
  // Memory from mmap is zero and is never reused in v1, so no clearing needed.
  auto* obj = new (base_ + top_) Object{klass, 0, 0};
  top_ += size;
  return obj;
}

bool Heap::contains(const void* p) const {
  auto* b = static_cast<const std::byte*>(p);
  return b >= base_ && b < base_ + top_;
}

size_t Heap::parse_size(const std::string& text) {
  if (text.empty()) return 0;
  size_t i = 0;
  uint64_t value = 0;
  while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) {
    value = value * 10 + static_cast<uint64_t>(text[i] - '0');
    if (value > (uint64_t{1} << 40)) return 0;
    ++i;
  }
  if (i == 0) return 0;
  uint64_t mult = 1;
  if (i < text.size()) {
    switch (std::tolower(static_cast<unsigned char>(text[i]))) {
      case 'k': mult = uint64_t{1} << 10; break;
      case 'm': mult = uint64_t{1} << 20; break;
      case 'g': mult = uint64_t{1} << 30; break;
      default: return 0;
    }
    if (i + 1 != text.size()) return 0;
  }
  return static_cast<size_t>(value * mult);
}

}  // namespace minijvm
