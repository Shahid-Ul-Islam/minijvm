// In-memory form of a parsed .class file (JVMS chapter 4).
//
// The parser checks structure only: lengths, constant-pool indices and tags,
// names and descriptors, attribute sizes and instruction boundaries. It does
// not resolve anything or run the type-checking verifier.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace minijvm {

enum class CpTag : uint8_t {
  Unusable = 0,  // index 0, and the slot after a Long or Double
  Utf8 = 1,
  Integer = 3,
  Float = 4,
  Long = 5,
  Double = 6,
  Class = 7,
  String = 8,
  Fieldref = 9,
  Methodref = 10,
  InterfaceMethodref = 11,
  NameAndType = 12,
  MethodHandle = 15,
  MethodType = 16,
  Dynamic = 17,
  InvokeDynamic = 18,
  Module = 19,
  Package = 20,
};

const char* cp_tag_name(CpTag tag);

struct CpEntry {
  CpTag tag = CpTag::Unusable;
  // Meaning by tag:
  //   Class, String, MethodType, Module, Package: a = name/descriptor index
  //   Fieldref, Methodref, InterfaceMethodref: a = class, b = name_and_type
  //   NameAndType: a = name, b = descriptor
  //   MethodHandle: a = reference_kind, b = reference_index
  //   Dynamic, InvokeDynamic: a = bootstrap_method_attr_index, b = name_and_type
  uint16_t a = 0;
  uint16_t b = 0;
  uint64_t bits = 0;  // Integer, Float (low 32 bits), Long, Double: raw bits
  std::string utf8;   // Utf8: the modified-UTF-8 bytes, validated
};

struct MemberRef {
  std::string_view class_name;
  std::string_view name;
  std::string_view descriptor;
};

class ConstantPool {
 public:
  ConstantPool() = default;
  explicit ConstantPool(std::vector<CpEntry> entries) : entries_(std::move(entries)) {}

  size_t size() const { return entries_.size(); }  // constant_pool_count
  CpTag tag(uint16_t index) const {
    return index < entries_.size() ? entries_[index].tag : CpTag::Unusable;
  }
  const CpEntry& at(uint16_t index) const { return entries_[index]; }

  // Typed accessors. They throw ClassFormatError naming the expected tag when
  // the index is out of range or holds a different kind of entry.
  const std::string& utf8(uint16_t index) const;
  const std::string& class_name(uint16_t index) const;
  const std::string& string_value(uint16_t index) const;  // CONSTANT_String's Utf8
  int32_t integer(uint16_t index) const;
  int64_t long_value(uint16_t index) const;
  MemberRef member_ref(uint16_t index) const;  // Fieldref/Methodref/InterfaceMethodref
  std::pair<std::string_view, std::string_view> name_and_type(uint16_t index) const;

  const CpEntry& expect(uint16_t index, CpTag tag) const;

 private:
  std::vector<CpEntry> entries_;
};

struct AttributeInfo {
  std::string name;
  std::vector<uint8_t> data;
};

struct ExceptionTableEntry {
  uint16_t start_pc = 0;
  uint16_t end_pc = 0;
  uint16_t handler_pc = 0;
  uint16_t catch_type = 0;  // 0 = any (finally)
};

struct LineNumberEntry {
  uint16_t start_pc = 0;
  uint16_t line = 0;
};

struct CodeAttribute {
  uint16_t max_stack = 0;
  uint16_t max_locals = 0;
  std::vector<uint8_t> code;
  std::vector<ExceptionTableEntry> exception_table;
  std::vector<LineNumberEntry> line_numbers;
  std::vector<AttributeInfo> attributes;  // other nested attributes, unparsed
};

namespace acc {
constexpr uint16_t kPublic = 0x0001;
constexpr uint16_t kPrivate = 0x0002;
constexpr uint16_t kProtected = 0x0004;
constexpr uint16_t kStatic = 0x0008;
constexpr uint16_t kFinal = 0x0010;
constexpr uint16_t kSuper = 0x0020;  // classes
constexpr uint16_t kSynchronized = 0x0020;  // methods
constexpr uint16_t kVolatile = 0x0040;
constexpr uint16_t kBridge = 0x0040;
constexpr uint16_t kVarargs = 0x0080;
constexpr uint16_t kNative = 0x0100;
constexpr uint16_t kInterface = 0x0200;
constexpr uint16_t kAbstract = 0x0400;
constexpr uint16_t kStrict = 0x0800;
constexpr uint16_t kSynthetic = 0x1000;
constexpr uint16_t kAnnotation = 0x2000;
constexpr uint16_t kEnum = 0x4000;
constexpr uint16_t kModule = 0x8000;
}  // namespace acc

struct FieldInfo {
  uint16_t access = 0;
  std::string name;
  std::string descriptor;
  uint16_t constant_value = 0;  // ConstantValue attribute's cp index, 0 if none
  std::vector<AttributeInfo> attributes;  // others, unparsed
};

struct MethodInfo {
  uint16_t access = 0;
  std::string name;
  std::string descriptor;
  std::optional<CodeAttribute> code;
  std::vector<std::string> exceptions;  // Exceptions attribute (throws clause)
  std::vector<AttributeInfo> attributes;  // others, unparsed
};

struct ClassFile {
  uint16_t minor_version = 0;
  uint16_t major_version = 0;
  ConstantPool cp;
  uint16_t access = 0;
  std::string this_class;
  std::string super_class;  // empty only for java/lang/Object
  std::vector<std::string> interfaces;
  std::vector<FieldInfo> fields;
  std::vector<MethodInfo> methods;
  std::string source_file;  // SourceFile attribute, empty if absent
  std::vector<AttributeInfo> attributes;  // others, unparsed

  const MethodInfo* find_method(std::string_view name, std::string_view descriptor) const;
};

// Oldest and newest class file major versions accepted (JDK 1.1 .. JDK 25).
constexpr uint16_t kMinMajorVersion = 45;
constexpr uint16_t kMaxMajorVersion = 69;

// Parses and structurally checks a class file. origin names the file in error
// messages. Throws ClassFormatError on any malformation.
ClassFile parse_class_file(std::span<const uint8_t> bytes, const std::string& origin);

// Decodes modified UTF-8 (already validated) into UTF-16 code units.
std::u16string decode_modified_utf8(std::string_view s);

}  // namespace minijvm
