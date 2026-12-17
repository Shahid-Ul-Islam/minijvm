// A minimal class file writer for unit tests: builds constant pools, fields
// and methods with raw bytecode so tests do not depend on javac.
#pragma once

#include <cstdint>
#include <map>
#include <utility>
#include <string>
#include <vector>

#include "classfile/classfile.h"

namespace minijvm::test {

class ClassBuilder {
 public:
  struct Code {
    uint16_t max_stack = 8;
    uint16_t max_locals = 8;
    std::vector<uint8_t> bytes;
    std::vector<ExceptionTableEntry> handlers;
  };

  explicit ClassBuilder(std::string name, std::string super = "java/lang/Object")
      : name_(std::move(name)), super_(std::move(super)) {}

  uint16_t access = acc::kPublic | acc::kSuper;
  uint16_t major = 65;
  uint16_t minor = 0;
  std::vector<std::string> interfaces;

  uint16_t utf8(const std::string& s) {
    std::string key = "U" + s;
    if (auto it = cache_.find(key); it != cache_.end()) return it->second;
    std::vector<uint8_t> e{1};
    put2(e, static_cast<uint16_t>(s.size()));
    e.insert(e.end(), s.begin(), s.end());
    return add(key, e);
  }
  uint16_t cls(const std::string& name) { return ref1(7, "C", name); }
  uint16_t string(const std::string& s) { return ref1(8, "S", s); }
  uint16_t integer(int32_t v) {
    std::vector<uint8_t> e{3};
    put4(e, static_cast<uint32_t>(v));
    return add("I" + std::to_string(v), e);
  }
  uint16_t long_(int64_t v) {
    std::vector<uint8_t> e{5};
    put4(e, static_cast<uint32_t>(static_cast<uint64_t>(v) >> 32));
    put4(e, static_cast<uint32_t>(v));
    uint16_t idx = add("J" + std::to_string(v), e);
    ++next_;  // occupies two slots
    return idx;
  }
  uint16_t name_and_type(const std::string& n, const std::string& d) {
    std::vector<uint8_t> e{12};
    put2(e, utf8(n));
    put2(e, utf8(d));
    return add("N" + n + ":" + d, e);
  }
  uint16_t fieldref(const std::string& c, const std::string& n, const std::string& d) { return member(9, c, n, d); }
  uint16_t methodref(const std::string& c, const std::string& n, const std::string& d) { return member(10, c, n, d); }
  uint16_t imethodref(const std::string& c, const std::string& n, const std::string& d) { return member(11, c, n, d); }

  // Appends a raw constant pool entry (for malformed-file tests).
  uint16_t raw_constant(std::vector<uint8_t> bytes) { return add("raw" + std::to_string(next_), bytes); }

  void field(uint16_t acc_flags, const std::string& n, const std::string& d, uint16_t constant_value = 0) {
    std::vector<uint8_t> f;
    put2(f, acc_flags);
    put2(f, utf8(n));
    put2(f, utf8(d));
    if (constant_value) {
      put2(f, 1);
      put2(f, utf8("ConstantValue"));
      put4(f, 2);
      put2(f, constant_value);
    } else {
      put2(f, 0);
    }
    fields_.push_back(f);
  }

  void method(uint16_t acc_flags, const std::string& n, const std::string& d, const Code* code) {
    std::vector<uint8_t> m;
    put2(m, acc_flags);
    put2(m, utf8(n));
    put2(m, utf8(d));
    if (code) {
      put2(m, 1);
      put2(m, utf8("Code"));
      std::vector<uint8_t> body;
      put2(body, code->max_stack);
      put2(body, code->max_locals);
      put4(body, static_cast<uint32_t>(code->bytes.size()));
      body.insert(body.end(), code->bytes.begin(), code->bytes.end());
      put2(body, static_cast<uint16_t>(code->handlers.size()));
      for (const auto& h : code->handlers) {
        put2(body, h.start_pc);
        put2(body, h.end_pc);
        put2(body, h.handler_pc);
        put2(body, h.catch_type);
      }
      put2(body, 0);  // no nested attributes
      put4(m, static_cast<uint32_t>(body.size()));
      m.insert(m.end(), body.begin(), body.end());
    } else {
      put2(m, 0);
    }
    methods_.push_back(m);
  }

  void method(uint16_t acc_flags, const std::string& n, const std::string& d, const Code& code) {
    method(acc_flags, n, d, &code);
  }

  // Adds a class-level attribute with a raw body.
  void attribute(const std::string& n, std::vector<uint8_t> body) {
    utf8_index_[n] = utf8(n);
    attributes_.emplace_back(n, std::move(body));
  }

  std::vector<uint8_t> build() {
    uint16_t this_idx = cls(name_);
    uint16_t super_idx = super_.empty() ? 0 : cls(super_);
    std::vector<uint16_t> iface_idx;
    for (const auto& i : interfaces) iface_idx.push_back(cls(i));
    std::vector<uint8_t> out;
    put4(out, 0xCAFEBABE);
    put2(out, minor);
    put2(out, major);
    put2(out, next_);
    out.insert(out.end(), pool_.begin(), pool_.end());
    put2(out, access);
    put2(out, this_idx);
    put2(out, super_idx);
    put2(out, static_cast<uint16_t>(iface_idx.size()));
    for (uint16_t i : iface_idx) put2(out, i);
    put2(out, static_cast<uint16_t>(fields_.size()));
    for (auto& f : fields_) out.insert(out.end(), f.begin(), f.end());
    put2(out, static_cast<uint16_t>(methods_.size()));
    for (auto& m : methods_) out.insert(out.end(), m.begin(), m.end());
    put2(out, static_cast<uint16_t>(attributes_.size()));
    for (auto& [n, body] : attributes_) {
      put2(out, utf8_index_.at(n));
      put4(out, static_cast<uint32_t>(body.size()));
      out.insert(out.end(), body.begin(), body.end());
    }
    return out;
  }

  static void put2(std::vector<uint8_t>& v, uint16_t x) {
    v.push_back(static_cast<uint8_t>(x >> 8));
    v.push_back(static_cast<uint8_t>(x));
  }
  static void put4(std::vector<uint8_t>& v, uint32_t x) {
    put2(v, static_cast<uint16_t>(x >> 16));
    put2(v, static_cast<uint16_t>(x));
  }

 private:
  uint16_t add(const std::string& key, const std::vector<uint8_t>& bytes) {
    if (auto it = cache_.find(key); it != cache_.end()) return it->second;
    uint16_t idx = next_++;
    pool_.insert(pool_.end(), bytes.begin(), bytes.end());
    cache_[key] = idx;
    return idx;
  }
  uint16_t ref1(uint8_t tag, const std::string& prefix, const std::string& s) {
    std::string key = prefix + s;
    if (auto it = cache_.find(key); it != cache_.end()) return it->second;
    std::vector<uint8_t> e{tag};
    put2(e, utf8(s));
    return add(key, e);
  }
  uint16_t member(uint8_t tag, const std::string& c, const std::string& n, const std::string& d) {
    std::string key = std::to_string(tag) + c + "." + n + ":" + d;
    if (auto it = cache_.find(key); it != cache_.end()) return it->second;
    std::vector<uint8_t> e{tag};
    put2(e, cls(c));
    put2(e, name_and_type(n, d));
    return add(key, e);
  }

  std::string name_;
  std::string super_;
  std::vector<uint8_t> pool_;
  uint16_t next_ = 1;
  std::map<std::string, uint16_t> cache_;
  std::vector<std::vector<uint8_t>> fields_;
  std::vector<std::vector<uint8_t>> methods_;
  std::vector<std::pair<std::string, std::vector<uint8_t>>> attributes_;
  std::map<std::string, uint16_t> utf8_index_;
};

}  // namespace minijvm::test
