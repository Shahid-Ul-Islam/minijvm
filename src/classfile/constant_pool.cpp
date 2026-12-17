#include "classfile/classfile.h"
#include "util/error.h"

namespace minijvm {

const char* cp_tag_name(CpTag tag) {
  switch (tag) {
    case CpTag::Unusable: return "unusable slot";
    case CpTag::Utf8: return "CONSTANT_Utf8";
    case CpTag::Integer: return "CONSTANT_Integer";
    case CpTag::Float: return "CONSTANT_Float";
    case CpTag::Long: return "CONSTANT_Long";
    case CpTag::Double: return "CONSTANT_Double";
    case CpTag::Class: return "CONSTANT_Class";
    case CpTag::String: return "CONSTANT_String";
    case CpTag::Fieldref: return "CONSTANT_Fieldref";
    case CpTag::Methodref: return "CONSTANT_Methodref";
    case CpTag::InterfaceMethodref: return "CONSTANT_InterfaceMethodref";
    case CpTag::NameAndType: return "CONSTANT_NameAndType";
    case CpTag::MethodHandle: return "CONSTANT_MethodHandle";
    case CpTag::MethodType: return "CONSTANT_MethodType";
    case CpTag::Dynamic: return "CONSTANT_Dynamic";
    case CpTag::InvokeDynamic: return "CONSTANT_InvokeDynamic";
    case CpTag::Module: return "CONSTANT_Module";
    case CpTag::Package: return "CONSTANT_Package";
  }
  return "unknown constant";
}

const CpEntry& ConstantPool::expect(uint16_t index, CpTag tag) const {
  if (index == 0 || index >= entries_.size() || entries_[index].tag != tag) {
    throw ClassFormatError("constant pool entry #" + std::to_string(index) + " is not a " + cp_tag_name(tag));
  }
  return entries_[index];
}

const std::string& ConstantPool::utf8(uint16_t index) const { return expect(index, CpTag::Utf8).utf8; }

const std::string& ConstantPool::class_name(uint16_t index) const {
  return utf8(expect(index, CpTag::Class).a);
}

const std::string& ConstantPool::string_value(uint16_t index) const {
  return utf8(expect(index, CpTag::String).a);
}

int32_t ConstantPool::integer(uint16_t index) const {
  return static_cast<int32_t>(static_cast<uint32_t>(expect(index, CpTag::Integer).bits));
}

int64_t ConstantPool::long_value(uint16_t index) const {
  return static_cast<int64_t>(expect(index, CpTag::Long).bits);
}

MemberRef ConstantPool::member_ref(uint16_t index) const {
  if (index == 0 || index >= entries_.size()) {
    throw ClassFormatError("constant pool index #" + std::to_string(index) + " out of range");
  }
  const CpEntry& e = entries_[index];
  if (e.tag != CpTag::Fieldref && e.tag != CpTag::Methodref && e.tag != CpTag::InterfaceMethodref) {
    throw ClassFormatError("constant pool entry #" + std::to_string(index) + " is not a member reference");
  }
  auto [name, desc] = name_and_type(e.b);
  return MemberRef{class_name(e.a), name, desc};
}

std::pair<std::string_view, std::string_view> ConstantPool::name_and_type(uint16_t index) const {
  const CpEntry& nt = expect(index, CpTag::NameAndType);
  return {utf8(nt.a), utf8(nt.b)};
}

const MethodInfo* ClassFile::find_method(std::string_view name, std::string_view descriptor) const {
  for (const MethodInfo& m : methods) {
    if (m.name == name && m.descriptor == descriptor) return &m;
  }
  return nullptr;
}

std::u16string decode_modified_utf8(std::string_view s) {
  std::u16string out;
  out.reserve(s.size());
  size_t i = 0;
  while (i < s.size()) {
    auto c = static_cast<uint8_t>(s[i]);
    if (c < 0x80) {
      out.push_back(c);
      i += 1;
    } else if ((c & 0xe0) == 0xc0 && i + 1 < s.size()) {
      out.push_back(static_cast<char16_t>(((c & 0x1f) << 6) | (s[i + 1] & 0x3f)));
      i += 2;
    } else if (i + 2 < s.size()) {
      out.push_back(static_cast<char16_t>(((c & 0x0f) << 12) | ((s[i + 1] & 0x3f) << 6) | (s[i + 2] & 0x3f)));
      i += 3;
    } else {
      break;  // unreachable for validated input
    }
  }
  return out;
}

}  // namespace minijvm
