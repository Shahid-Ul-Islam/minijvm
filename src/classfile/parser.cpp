// Class file parser. Every read is bounds-checked; every constant-pool
// reference is checked for range and tag before anything uses it.
#include <algorithm>
#include <set>
#include <utility>

#include "classfile/classfile.h"
#include "classfile/descriptor.h"
#include "classfile/opcodes.h"
#include "util/error.h"

namespace minijvm {
namespace {

class Reader {
 public:
  Reader(std::span<const uint8_t> data, const std::string& origin, size_t base)
      : data_(data), origin_(origin), base_(base) {}

  uint8_t u1(const char* what) {
    need(1, what);
    return data_[pos_++];
  }
  uint16_t u2(const char* what) {
    need(2, what);
    uint16_t v = static_cast<uint16_t>((data_[pos_] << 8) | data_[pos_ + 1]);
    pos_ += 2;
    return v;
  }
  uint32_t u4(const char* what) {
    need(4, what);
    uint32_t v = (uint32_t{data_[pos_]} << 24) | (uint32_t{data_[pos_ + 1]} << 16) |
                 (uint32_t{data_[pos_ + 2]} << 8) | uint32_t{data_[pos_ + 3]};
    pos_ += 4;
    return v;
  }
  std::span<const uint8_t> bytes(size_t n, const char* what) {
    need(n, what);
    auto s = data_.subspan(pos_, n);
    pos_ += n;
    return s;
  }
  // A reader over the next n bytes, which are consumed from this one.
  Reader sub(size_t n, const char* what) {
    size_t at = base_ + pos_;
    return Reader(bytes(n, what), origin_, at);
  }

  bool at_end() const { return pos_ == data_.size(); }
  size_t remaining() const { return data_.size() - pos_; }
  size_t offset() const { return base_ + pos_; }

  [[noreturn]] void fail(const std::string& msg) const {
    throw ClassFormatError(origin_ + ": " + msg + " (at byte offset " + std::to_string(offset()) + ")");
  }

 private:
  void need(size_t n, const char* what) {
    if (data_.size() - pos_ < n) fail(std::string("truncated class file while reading ") + what);
  }

  std::span<const uint8_t> data_;
  const std::string& origin_;
  size_t base_;
  size_t pos_ = 0;
};

bool is_valid_modified_utf8(std::span<const uint8_t> s) {
  size_t i = 0;
  while (i < s.size()) {
    uint8_t c = s[i];
    if (c == 0 || c >= 0xf0) return false;
    if (c < 0x80) {
      i += 1;
    } else if ((c & 0xe0) == 0xc0) {
      if (i + 1 >= s.size() || (s[i + 1] & 0xc0) != 0x80) return false;
      i += 2;
    } else if ((c & 0xf0) == 0xe0) {
      if (i + 2 >= s.size() || (s[i + 1] & 0xc0) != 0x80 || (s[i + 2] & 0xc0) != 0x80) return false;
      i += 3;
    } else {
      return false;  // stray continuation byte
    }
  }
  return true;
}

int16_t s2_at(const std::vector<uint8_t>& code, size_t at) {
  return static_cast<int16_t>((code[at] << 8) | code[at + 1]);
}
int32_t s4_at(const std::vector<uint8_t>& code, size_t at) {
  return static_cast<int32_t>((uint32_t{code[at]} << 24) | (uint32_t{code[at + 1]} << 16) |
                              (uint32_t{code[at + 2]} << 8) | uint32_t{code[at + 3]});
}
uint16_t u2_at(const std::vector<uint8_t>& code, size_t at) {
  return static_cast<uint16_t>((code[at] << 8) | code[at + 1]);
}

class Parser {
 public:
  Parser(std::span<const uint8_t> bytes, const std::string& origin)
      : origin_(origin), r_(bytes, origin_, 0) {}

  ClassFile parse() {
    if (r_.u4("magic") != 0xCAFEBABE) fail_at(0, "bad magic number (not a class file)");
    cf_.minor_version = r_.u2("minor_version");
    cf_.major_version = r_.u2("major_version");
    if (cf_.major_version < kMinMajorVersion || cf_.major_version > kMaxMajorVersion) {
      fail_at(6, "unsupported class file version " + std::to_string(cf_.major_version) + "." +
                     std::to_string(cf_.minor_version) + " (supported: " +
                     std::to_string(kMinMajorVersion) + " to " + std::to_string(kMaxMajorVersion) + ")");
    }
    if (cf_.major_version >= 56 && cf_.minor_version == 0xffff) {
      fail_at(4, "class file uses preview features, which are not supported");
    }
    parse_constant_pool();
    parse_class_header();
    parse_fields();
    parse_methods();
    parse_class_attributes();
    if (!r_.at_end()) r_.fail("unexpected bytes after the end of the class file");
    check_bootstrap_refs();
    return std::move(cf_);
  }

 private:
  [[noreturn]] void fail(const std::string& msg) const { r_.fail(msg); }
  [[noreturn]] void fail_at(size_t offset, const std::string& msg) const {
    throw ClassFormatError(origin_ + ": " + msg + " (at byte offset " + std::to_string(offset) + ")");
  }
  [[noreturn]] void fail_plain(const std::string& msg) const {
    throw ClassFormatError(origin_ + ": " + msg);
  }

  // ------------------------------------------------------------ constant pool

  void parse_constant_pool() {
    uint16_t count = r_.u2("constant_pool_count");
    if (count == 0) fail("constant_pool_count is 0");
    std::vector<CpEntry> entries(count);
    for (uint32_t i = 1; i < count; ++i) {
      CpEntry& e = entries[i];
      size_t at = r_.offset();
      uint8_t tag = r_.u1("constant pool tag");
      switch (tag) {
        case 1: {
          uint16_t len = r_.u2("CONSTANT_Utf8 length");
          auto s = r_.bytes(len, "CONSTANT_Utf8 bytes");
          if (!is_valid_modified_utf8(s)) fail_at(at, "malformed modified UTF-8 in constant #" + std::to_string(i));
          e.utf8.assign(s.begin(), s.end());
          break;
        }
        case 3: case 4:
          e.bits = r_.u4("CONSTANT_Integer/Float");
          break;
        case 5: case 6: {
          if (i + 1 >= count) fail_at(at, "8-byte constant #" + std::to_string(i) + " is the last constant pool slot");
          uint64_t hi = r_.u4("CONSTANT_Long/Double high bytes");
          uint64_t lo = r_.u4("CONSTANT_Long/Double low bytes");
          e.bits = (hi << 32) | lo;
          break;
        }
        case 7: case 8: case 16: case 19: case 20:
          e.a = r_.u2("constant name/descriptor index");
          break;
        case 9: case 10: case 11: case 12: case 17: case 18:
          e.a = r_.u2("constant first index");
          e.b = r_.u2("constant second index");
          break;
        case 15:
          e.a = r_.u1("CONSTANT_MethodHandle reference_kind");
          e.b = r_.u2("CONSTANT_MethodHandle reference_index");
          break;
        default:
          fail_at(at, "invalid constant pool tag " + std::to_string(tag) + " at constant #" + std::to_string(i));
      }
      e.tag = static_cast<CpTag>(tag);
      if (tag == 5 || tag == 6) ++i;  // the next slot is unusable
    }
    cf_.cp = ConstantPool(std::move(entries));
    check_constant_pool();
  }

  void check_constant_pool() {
    const ConstantPool& cp = cf_.cp;
    for (uint16_t i = 1; i < cp.size(); ++i) {
      const CpEntry& e = cp.at(i);
      std::string where = "constant #" + std::to_string(i) + " (" + cp_tag_name(e.tag) + ")";
      auto want = [&](uint16_t index, CpTag tag) -> const CpEntry& {
        if (index == 0 || index >= cp.size() || cp.tag(index) != tag) {
          fail_plain(where + " refers to #" + std::to_string(index) + ", which is not a " + cp_tag_name(tag));
        }
        return cp.at(index);
      };
      switch (e.tag) {
        case CpTag::Class: {
          const std::string& n = want(e.a, CpTag::Utf8).utf8;
          if (!is_valid_class_name(n)) fail_plain(where + " has invalid class name '" + n + "'");
          break;
        }
        case CpTag::String:
          want(e.a, CpTag::Utf8);
          break;
        case CpTag::Fieldref: case CpTag::Methodref: case CpTag::InterfaceMethodref: {
          want(e.a, CpTag::Class);
          const CpEntry& nt = want(e.b, CpTag::NameAndType);
          const std::string& name = want(nt.a, CpTag::Utf8).utf8;
          const std::string& desc = want(nt.b, CpTag::Utf8).utf8;
          if (e.tag == CpTag::Fieldref) {
            if (!is_valid_member_name(name, false)) fail_plain(where + " has invalid field name '" + name + "'");
            if (!is_valid_field_descriptor(desc)) fail_plain(where + " has invalid field descriptor '" + desc + "'");
          } else {
            if (!is_valid_member_name(name, true) || name == "<clinit>") {
              fail_plain(where + " has invalid method name '" + name + "'");
            }
            auto md = parse_method_descriptor(desc);
            if (!md) fail_plain(where + " has invalid method descriptor '" + desc + "'");
            if (name == "<init>" && md->ret != "V") fail_plain(where + ": <init> must return void");
          }
          break;
        }
        case CpTag::NameAndType:
          want(e.a, CpTag::Utf8);
          want(e.b, CpTag::Utf8);
          break;
        case CpTag::MethodHandle: {
          uint16_t kind = e.a;
          if (kind < 1 || kind > 9) fail_plain(where + " has invalid reference_kind " + std::to_string(kind));
          CpTag t = cp.tag(e.b);
          bool ok = false;
          if (kind <= 4) ok = t == CpTag::Fieldref;
          else if (kind == 5 || kind == 8) ok = t == CpTag::Methodref;
          else if (kind == 9) ok = t == CpTag::InterfaceMethodref;
          else ok = t == CpTag::Methodref || t == CpTag::InterfaceMethodref;
          if (!ok) fail_plain(where + " refers to #" + std::to_string(e.b) + ", the wrong kind of member reference");
          break;
        }
        case CpTag::MethodType: {
          const std::string& d = want(e.a, CpTag::Utf8).utf8;
          if (!parse_method_descriptor(d)) fail_plain(where + " has invalid method descriptor '" + d + "'");
          break;
        }
        case CpTag::Dynamic: case CpTag::InvokeDynamic: {
          const CpEntry& nt = want(e.b, CpTag::NameAndType);
          const std::string& desc = want(nt.b, CpTag::Utf8).utf8;
          bool ok = e.tag == CpTag::Dynamic ? is_valid_field_descriptor(desc)
                                            : parse_method_descriptor(desc).has_value();
          if (!ok) fail_plain(where + " has invalid descriptor '" + desc + "'");
          uses_bootstrap_ = true;
          max_bootstrap_index_ = std::max<int>(max_bootstrap_index_, e.a);
          break;
        }
        case CpTag::Module: case CpTag::Package:
          want(e.a, CpTag::Utf8);
          break;
        default:
          break;
      }
    }
  }

  // Index must be 0 or a valid entry of the given tag.
  const std::string& class_at(uint16_t index, const char* what) {
    if (cf_.cp.tag(index) != CpTag::Class) {
      fail(std::string(what) + " #" + std::to_string(index) + " is not a CONSTANT_Class");
    }
    return cf_.cp.class_name(index);
  }
  const std::string& utf8_at(uint16_t index, const char* what) {
    if (cf_.cp.tag(index) != CpTag::Utf8) {
      fail(std::string(what) + " #" + std::to_string(index) + " is not a CONSTANT_Utf8");
    }
    return cf_.cp.utf8(index);
  }

  // ------------------------------------------------------------ class header

  void parse_class_header() {
    cf_.access = r_.u2("access_flags");
    if (cf_.access & acc::kModule) fail("module-info is not a loadable class");
    bool is_interface = cf_.access & acc::kInterface;
    if (is_interface) {
      if (!(cf_.access & acc::kAbstract) || (cf_.access & (acc::kFinal | acc::kEnum))) {
        fail("interface has illegal access flags " + hex(cf_.access, 4));
      }
    } else if ((cf_.access & acc::kFinal) && (cf_.access & acc::kAbstract)) {
      fail("class is both final and abstract");
    } else if (cf_.access & acc::kAnnotation) {
      fail("annotation flag on a class that is not an interface");
    }
    cf_.this_class = class_at(r_.u2("this_class"), "this_class");
    if (cf_.this_class[0] == '[') fail("this_class is an array type");
    uint16_t super_index = r_.u2("super_class");
    if (super_index == 0) {
      if (cf_.this_class != "java/lang/Object") fail("class other than java/lang/Object has no superclass");
    } else {
      cf_.super_class = class_at(super_index, "super_class");
      if (cf_.super_class[0] == '[') fail("superclass is an array type");
      if (cf_.this_class == "java/lang/Object") fail("java/lang/Object must not have a superclass");
      if (is_interface && cf_.super_class != "java/lang/Object") fail("interface superclass must be java/lang/Object");
    }
    uint16_t n = r_.u2("interfaces_count");
    for (uint16_t i = 0; i < n; ++i) {
      cf_.interfaces.push_back(class_at(r_.u2("interface index"), "interface"));
    }
  }

  // ------------------------------------------------------------ attributes

  // Reads one attribute header; returns its name and a reader over its body.
  std::pair<std::string, Reader> attribute_header() {
    const std::string& name = utf8_at(r_.u2("attribute_name_index"), "attribute name");
    uint32_t len = r_.u4("attribute_length");
    return {name, r_.sub(len, ("attribute " + name).c_str())};
  }

  static AttributeInfo raw(const std::string& name, Reader& body) {
    auto b = body.bytes(body.remaining(), "attribute body");
    return AttributeInfo{name, std::vector<uint8_t>(b.begin(), b.end())};
  }

  void expect_consumed(Reader& body, const std::string& name) {
    if (!body.at_end()) body.fail("attribute " + name + " is longer than its contents");
  }

  // ------------------------------------------------------------ fields

  void parse_fields() {
    uint16_t n = r_.u2("fields_count");
    std::set<std::pair<std::string, std::string>> seen;
    bool is_interface = cf_.access & acc::kInterface;
    for (uint16_t i = 0; i < n; ++i) {
      FieldInfo f;
      f.access = r_.u2("field access_flags");
      f.name = utf8_at(r_.u2("field name_index"), "field name");
      f.descriptor = utf8_at(r_.u2("field descriptor_index"), "field descriptor");
      std::string where = "field " + f.name;
      if (!is_valid_member_name(f.name, false)) fail("invalid field name '" + f.name + "'");
      if (!is_valid_field_descriptor(f.descriptor)) fail(where + " has invalid descriptor '" + f.descriptor + "'");
      int vis = !!(f.access & acc::kPublic) + !!(f.access & acc::kPrivate) + !!(f.access & acc::kProtected);
      if (vis > 1) fail(where + " has more than one access modifier");
      if ((f.access & acc::kFinal) && (f.access & acc::kVolatile)) fail(where + " is both final and volatile");
      if (is_interface && (f.access & (acc::kPublic | acc::kStatic | acc::kFinal)) !=
                              (acc::kPublic | acc::kStatic | acc::kFinal)) {
        fail("interface " + where + " must be public static final");
      }
      if (!seen.insert({f.name, f.descriptor}).second) fail("duplicate " + where + " " + f.descriptor);

      uint16_t na = r_.u2("field attributes_count");
      for (uint16_t a = 0; a < na; ++a) {
        auto [name, body] = attribute_header();
        if (name == "ConstantValue") {
          if (f.constant_value != 0) body.fail(where + " has two ConstantValue attributes");
          uint16_t idx = body.u2("ConstantValue index");
          expect_consumed(body, name);
          check_constant_value(f, idx);
          f.constant_value = idx;
        } else {
          f.attributes.push_back(raw(name, body));
        }
      }
      cf_.fields.push_back(std::move(f));
    }
  }

  void check_constant_value(const FieldInfo& f, uint16_t idx) {
    CpTag want;
    switch (f.descriptor[0]) {
      case 'I': case 'S': case 'C': case 'B': case 'Z': want = CpTag::Integer; break;
      case 'J': want = CpTag::Long; break;
      case 'F': want = CpTag::Float; break;
      case 'D': want = CpTag::Double; break;
      default:
        if (f.descriptor == "Ljava/lang/String;") {
          want = CpTag::String;
          break;
        }
        fail("field " + f.name + " of type " + f.descriptor + " cannot have a ConstantValue");
    }
    if (cf_.cp.tag(idx) != want) {
      fail("ConstantValue of field " + f.name + " refers to #" + std::to_string(idx) + ", which is not a " +
           cp_tag_name(want));
    }
  }

  // ------------------------------------------------------------ methods

  void parse_methods() {
    uint16_t n = r_.u2("methods_count");
    std::set<std::pair<std::string, std::string>> seen;
    for (uint16_t i = 0; i < n; ++i) {
      MethodInfo m;
      m.access = r_.u2("method access_flags");
      m.name = utf8_at(r_.u2("method name_index"), "method name");
      m.descriptor = utf8_at(r_.u2("method descriptor_index"), "method descriptor");
      std::string where = "method " + m.name + m.descriptor;
      if (!is_valid_member_name(m.name, true)) fail("invalid method name '" + m.name + "'");
      auto md = parse_method_descriptor(m.descriptor);
      if (!md) fail("method " + m.name + " has invalid descriptor '" + m.descriptor + "'");
      bool is_static = m.access & acc::kStatic;
      if (m.name == "<clinit>") {
        if (m.descriptor != "()V") fail(where + ": <clinit> must have descriptor ()V");
        if (cf_.major_version >= 51 && !is_static) fail(where + ": <clinit> must be static");
      }
      if (m.name == "<init>") {
        if (md->ret != "V") fail(where + ": <init> must return void");
        if (is_static) fail(where + ": <init> must not be static");
      }
      int vis = !!(m.access & acc::kPublic) + !!(m.access & acc::kPrivate) + !!(m.access & acc::kProtected);
      if (vis > 1) fail(where + " has more than one access modifier");
      if ((m.access & acc::kAbstract) &&
          (m.access & (acc::kPrivate | acc::kStatic | acc::kFinal | acc::kNative | acc::kSynchronized))) {
        fail(where + " is abstract but also private, static, final, native or synchronized");
      }
      if (!seen.insert({m.name, m.descriptor}).second) fail("duplicate " + where);

      uint16_t na = r_.u2("method attributes_count");
      bool have_exceptions = false;
      for (uint16_t a = 0; a < na; ++a) {
        auto [name, body] = attribute_header();
        if (name == "Code") {
          if (m.code) body.fail(where + " has two Code attributes");
          m.code = parse_code(body, where, md->arg_slots + (is_static ? 0 : 1));
        } else if (name == "Exceptions") {
          if (have_exceptions) body.fail(where + " has two Exceptions attributes");
          have_exceptions = true;
          uint16_t count = body.u2("number_of_exceptions");
          for (uint16_t k = 0; k < count; ++k) {
            uint16_t idx = body.u2("exception index");
            if (cf_.cp.tag(idx) != CpTag::Class) body.fail(where + ": Exceptions entry is not a CONSTANT_Class");
            m.exceptions.push_back(cf_.cp.class_name(idx));
          }
          expect_consumed(body, name);
        } else {
          m.attributes.push_back(raw(name, body));
        }
      }
      bool needs_code = !(m.access & (acc::kAbstract | acc::kNative));
      if (needs_code && !m.code) fail(where + " has no Code attribute");
      if (!needs_code && m.code) fail(where + " is abstract or native but has a Code attribute");
      cf_.methods.push_back(std::move(m));
    }
  }

  CodeAttribute parse_code(Reader& body, const std::string& where, int arg_slots) {
    CodeAttribute c;
    c.max_stack = body.u2("max_stack");
    c.max_locals = body.u2("max_locals");
    if (c.max_locals < arg_slots) {
      body.fail(where + ": max_locals " + std::to_string(c.max_locals) + " is smaller than the " +
                std::to_string(arg_slots) + " slots its arguments need");
    }
    uint32_t len = body.u4("code_length");
    if (len == 0 || len > 65535) body.fail(where + ": code_length " + std::to_string(len) + " out of range 1..65535");
    auto code = body.bytes(len, "code");
    c.code.assign(code.begin(), code.end());
    std::vector<bool> starts = check_instructions(c, where);
    auto boundary = [&](uint32_t pc) { return pc < len && starts[pc]; };

    uint16_t ne = body.u2("exception_table_length");
    for (uint16_t i = 0; i < ne; ++i) {
      ExceptionTableEntry e;
      e.start_pc = body.u2("start_pc");
      e.end_pc = body.u2("end_pc");
      e.handler_pc = body.u2("handler_pc");
      e.catch_type = body.u2("catch_type");
      if (!boundary(e.start_pc) || !(e.end_pc == len || boundary(e.end_pc)) || e.start_pc >= e.end_pc ||
          !boundary(e.handler_pc)) {
        body.fail(where + ": exception table entry " + std::to_string(i) + " has an invalid pc range");
      }
      if (e.catch_type != 0 && cf_.cp.tag(e.catch_type) != CpTag::Class) {
        body.fail(where + ": exception table catch_type is not a CONSTANT_Class");
      }
      c.exception_table.push_back(e);
    }

    uint16_t na = body.u2("Code attributes_count");
    for (uint16_t a = 0; a < na; ++a) {
      const std::string& name = utf8_at(body.u2("attribute_name_index"), "attribute name");
      uint32_t alen = body.u4("attribute_length");
      Reader ab = body.sub(alen, ("attribute " + name).c_str());
      if (name == "LineNumberTable") {
        uint16_t count = ab.u2("line_number_table_length");
        for (uint16_t k = 0; k < count; ++k) {
          LineNumberEntry ln;
          ln.start_pc = ab.u2("line start_pc");
          ln.line = ab.u2("line_number");
          if (ln.start_pc >= len) ab.fail(where + ": LineNumberTable start_pc out of range");
          c.line_numbers.push_back(ln);
        }
        expect_consumed(ab, name);
      } else {
        c.attributes.push_back(raw(name, ab));
      }
    }
    expect_consumed(body, "Code");
    return c;
  }

  // Walks the bytecode: every instruction must be defined and fit, branch
  // targets must land on instruction starts, local variable indices must be
  // below max_locals, and constant-pool operands must have the right tag.
  // Returns the instruction-start map.
  std::vector<bool> check_instructions(const CodeAttribute& c, const std::string& where) {
    const auto& code = c.code;
    const uint32_t len = static_cast<uint32_t>(code.size());
    std::vector<bool> starts(len, false);
    std::vector<std::pair<uint32_t, int64_t>> branches;  // (from pc, target)
    auto bad = [&](uint32_t pc, const std::string& msg) {
      fail_plain(where + ": bytecode offset " + std::to_string(pc) + ": " + msg);
    };
    auto local = [&](uint32_t pc, uint32_t index, int slots) {
      if (index + slots > c.max_locals) bad(pc, "local variable " + std::to_string(index) + " out of range");
    };
    auto cp_ref = [&](uint32_t pc, uint16_t index, std::initializer_list<CpTag> tags) {
      CpTag t = cf_.cp.tag(index);
      for (CpTag want : tags) {
        if (t == want) return;
      }
      bad(pc, opcode_name(code[pc]) + " operand #" + std::to_string(index) + " is a " + cp_tag_name(t) +
                  ", which this instruction cannot use");
    };

    uint32_t pc = 0;
    while (pc < len) {
      uint32_t n = instruction_length(code, pc);
      uint8_t opc = code[pc];
      if (n == 0) {
        if (opc > kMaxOpcode) bad(pc, "invalid opcode " + hex(opc));
        bad(pc, "malformed or truncated " + opcode_name(opc) + " instruction");
      }
      starts[pc] = true;
      switch (opc) {
        case op::iload: case op::fload: case op::aload: case op::istore: case op::fstore: case op::astore:
        case op::ret:
          local(pc, code[pc + 1], 1);
          break;
        case op::lload: case op::dload: case op::lstore: case op::dstore:
          local(pc, code[pc + 1], 2);
          break;
        case op::iinc:
          local(pc, code[pc + 1], 1);
          break;
        case op::wide: {
          uint8_t inner = code[pc + 1];
          int slots = (inner == op::lload || inner == op::dload || inner == op::lstore || inner == op::dstore) ? 2 : 1;
          local(pc, u2_at(code, pc + 2), slots);
          break;
        }
        case op::ldc:
          cp_ref(pc, code[pc + 1], {CpTag::Integer, CpTag::Float, CpTag::String, CpTag::Class, CpTag::MethodType,
                                    CpTag::MethodHandle, CpTag::Dynamic});
          break;
        case op::ldc_w:
          cp_ref(pc, u2_at(code, pc + 1), {CpTag::Integer, CpTag::Float, CpTag::String, CpTag::Class,
                                           CpTag::MethodType, CpTag::MethodHandle, CpTag::Dynamic});
          break;
        case op::ldc2_w:
          cp_ref(pc, u2_at(code, pc + 1), {CpTag::Long, CpTag::Double});
          break;
        case op::getstatic: case op::putstatic: case op::getfield: case op::putfield:
          cp_ref(pc, u2_at(code, pc + 1), {CpTag::Fieldref});
          break;
        case op::invokevirtual:
          cp_ref(pc, u2_at(code, pc + 1), {CpTag::Methodref});
          break;
        case op::invokespecial: case op::invokestatic:
          cp_ref(pc, u2_at(code, pc + 1), {CpTag::Methodref, CpTag::InterfaceMethodref});
          if (cf_.cp.member_ref(u2_at(code, pc + 1)).name == "<init>" && opc == op::invokestatic) {
            bad(pc, "invokestatic of <init>");
          }
          break;
        case op::invokeinterface:
          cp_ref(pc, u2_at(code, pc + 1), {CpTag::InterfaceMethodref});
          if (code[pc + 3] == 0 || code[pc + 4] != 0) bad(pc, "invokeinterface has bad count or padding byte");
          break;
        case op::invokedynamic:
          cp_ref(pc, u2_at(code, pc + 1), {CpTag::InvokeDynamic});
          if (code[pc + 3] != 0 || code[pc + 4] != 0) bad(pc, "invokedynamic padding bytes are not zero");
          break;
        case op::new_: case op::anewarray: case op::checkcast: case op::instanceof:
          cp_ref(pc, u2_at(code, pc + 1), {CpTag::Class});
          break;
        case op::multianewarray:
          cp_ref(pc, u2_at(code, pc + 1), {CpTag::Class});
          if (code[pc + 3] == 0) bad(pc, "multianewarray with zero dimensions");
          break;
        case op::newarray:
          if (code[pc + 1] < 4 || code[pc + 1] > 11) bad(pc, "newarray with invalid element type " + std::to_string(code[pc + 1]));
          break;
        case op::goto_w: case op::jsr_w:
          branches.push_back({pc, int64_t{pc} + s4_at(code, pc + 1)});
          break;
        case op::tableswitch: case op::lookupswitch: {
          uint32_t base = (pc + 4) & ~3u;
          branches.push_back({pc, int64_t{pc} + s4_at(code, base)});
          if (opc == op::tableswitch) {
            int32_t low = s4_at(code, base + 4), high = s4_at(code, base + 8);
            for (int64_t k = 0; k <= int64_t{high} - low; ++k) {
              branches.push_back({pc, int64_t{pc} + s4_at(code, base + 12 + 4 * static_cast<uint32_t>(k))});
            }
          } else {
            int32_t npairs = s4_at(code, base + 4);
            int64_t prev = 0;
            for (int32_t k = 0; k < npairs; ++k) {
              int32_t key = s4_at(code, base + 8 + 8 * static_cast<uint32_t>(k));
              if (k > 0 && key <= prev) bad(pc, "lookupswitch keys are not sorted");
              prev = key;
              branches.push_back({pc, int64_t{pc} + s4_at(code, base + 12 + 8 * static_cast<uint32_t>(k))});
            }
          }
          break;
        }
        default:
          if ((opc >= op::ifeq && opc <= op::jsr) || opc == op::ifnull || opc == op::ifnonnull) {
            branches.push_back({pc, int64_t{pc} + s2_at(code, pc + 1)});
          }
          break;
      }
      pc += n;
    }
    for (auto [from, target] : branches) {
      if (target < 0 || target >= len || !starts[static_cast<size_t>(target)]) {
        bad(from, "branch target " + std::to_string(target) + " is not the start of an instruction");
      }
    }
    return starts;
  }

  // ------------------------------------------------------------ class attributes

  void parse_class_attributes() {
    uint16_t n = r_.u2("class attributes_count");
    for (uint16_t i = 0; i < n; ++i) {
      auto [name, body] = attribute_header();
      if (name == "SourceFile") {
        cf_.source_file = utf8_at(body.u2("sourcefile_index"), "SourceFile");
        expect_consumed(body, name);
      } else if (name == "BootstrapMethods") {
        Reader probe = body;
        uint16_t count = probe.u2("num_bootstrap_methods");
        for (uint16_t k = 0; k < count; ++k) {
          uint16_t mh = probe.u2("bootstrap_method_ref");
          if (cf_.cp.tag(mh) != CpTag::MethodHandle) probe.fail("bootstrap method is not a CONSTANT_MethodHandle");
          uint16_t nargs = probe.u2("num_bootstrap_arguments");
          for (uint16_t j = 0; j < nargs; ++j) {
            uint16_t arg = probe.u2("bootstrap argument");
            if (arg == 0 || arg >= cf_.cp.size() || cf_.cp.tag(arg) == CpTag::Unusable) {
              probe.fail("bootstrap argument #" + std::to_string(arg) + " is not a valid constant");
            }
          }
        }
        expect_consumed(probe, name);
        bootstrap_count_ = count;
        cf_.attributes.push_back(raw(name, body));
      } else {
        cf_.attributes.push_back(raw(name, body));
      }
    }
  }

  void check_bootstrap_refs() {
    if (uses_bootstrap_ && max_bootstrap_index_ >= bootstrap_count_) {
      fail_plain("constant pool refers to bootstrap method " + std::to_string(max_bootstrap_index_) +
                 " but the BootstrapMethods attribute has " + std::to_string(bootstrap_count_));
    }
  }

  std::string origin_;
  Reader r_;
  ClassFile cf_;
  bool uses_bootstrap_ = false;
  int max_bootstrap_index_ = -1;
  int bootstrap_count_ = 0;
};

}  // namespace

ClassFile parse_class_file(std::span<const uint8_t> bytes, const std::string& origin) {
  return Parser(bytes, origin).parse();
}

}  // namespace minijvm
