// The Java heap and the layout of objects in it.
//
// Every object starts with a 16-byte header: the class pointer, an identity
// hash (assigned lazily, kept in the header so a moving collector can keep it
// stable) and 32 reserved bits for future GC marks and lock state. Arrays add
// a 32-bit length; elements start at kArrayDataOffset. Instance fields follow
// the header at offsets chosen by the class loader.
//
// v1 has no collector: the heap is one contiguous region reserved up front and
// filled by bump allocation until the configured limit is reached. Keeping all
// objects in one region with self-describing headers is what a later
// mark-compact or copying collector needs to walk and move them.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace minijvm {

class Class;

struct Object {
  Class* klass;
  uint32_t hash;     // identity hash; 0 until first requested
  uint32_t gc_bits;  // reserved for the collector
};
static_assert(sizeof(Object) == 16);

struct ArrayObject : Object {
  int32_t length;
  int32_t reserved;
};
static_assert(sizeof(ArrayObject) == 24);

constexpr size_t kObjectHeaderSize = sizeof(Object);
constexpr size_t kArrayDataOffset = sizeof(ArrayObject);
constexpr size_t kObjectAlignment = 8;

inline std::byte* raw_bytes(Object* o) { return reinterpret_cast<std::byte*>(o); }

// Field and element access by byte offset. memcpy keeps the accesses free of
// aliasing and alignment assumptions; compilers turn it into a plain load.
template <class T>
T load(const Object* o, size_t offset) {
  T v;
  std::memcpy(&v, reinterpret_cast<const std::byte*>(o) + offset, sizeof v);
  return v;
}

template <class T>
void store(Object* o, size_t offset, T v) {
  std::memcpy(raw_bytes(o) + offset, &v, sizeof v);
}

template <class T>
T* array_data(ArrayObject* a) {
  return reinterpret_cast<T*>(raw_bytes(a) + kArrayDataOffset);
}

class Heap {
 public:
  static constexpr size_t kDefaultLimit = size_t{512} << 20;  // 512 MiB

  explicit Heap(size_t limit_bytes);
  ~Heap();
  Heap(const Heap&) = delete;
  Heap& operator=(const Heap&) = delete;

  // Returns zeroed, 8-byte aligned memory of at least `bytes` bytes with the
  // header's class pointer set, or nullptr when the limit would be exceeded.
  Object* allocate(size_t bytes, Class* klass);

  size_t used() const { return top_; }
  size_t limit() const { return limit_; }
  bool contains(const void* p) const;

  // Parses sizes like "64m", "1g", "4096k" or plain bytes. Returns 0 if invalid.
  static size_t parse_size(const std::string& text);

 private:
  std::byte* base_ = nullptr;
  size_t limit_ = 0;
  size_t top_ = 0;
};

}  // namespace minijvm
