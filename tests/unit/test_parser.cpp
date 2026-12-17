#include <doctest.h>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>

#include "class_builder.h"
#include "classfile/classfile.h"
#include "classfile/descriptor.h"
#include "classfile/opcodes.h"
#include "util/error.h"

using namespace minijvm;
using minijvm::test::ClassBuilder;

namespace {

ClassFile parse(const std::vector<uint8_t>& bytes) { return parse_class_file(bytes, "Test.class"); }

// Parses and returns the ClassFormatError message, or "" if parsing succeeded.
std::string parse_error(const std::vector<uint8_t>& bytes) {
  try {
    parse(bytes);
  } catch (const ClassFormatError& e) {
    return e.what();
  }
  return "";
}

bool contains(const std::string& haystack, const std::string& needle) {
  return haystack.find(needle) != std::string::npos;
}

ClassBuilder::Code code_of(std::vector<uint8_t> bytes, uint16_t max_locals = 4) {
  ClassBuilder::Code c;
  c.bytes = std::move(bytes);
  c.max_locals = max_locals;
  return c;
}

// A small valid class used as the base for mutation tests.
std::vector<uint8_t> sample_class() {
  ClassBuilder b("demo/Sample");
  b.field(acc::kPrivate, "count", "I");
  b.field(acc::kStatic | acc::kFinal, "LIMIT", "J", b.long_(1234567890123LL));
  b.field(acc::kStatic | acc::kFinal, "NAME", "Ljava/lang/String;", b.string("hello"));
  uint16_t obj_init = b.methodref("java/lang/Object", "<init>", "()V");
  b.method(acc::kPublic, "<init>", "()V",
           code_of({op::aload_0, op::invokespecial, static_cast<uint8_t>(obj_init >> 8),
                    static_cast<uint8_t>(obj_init), op::return_}));
  // static int add(int a, int b) { return a + b; }
  b.method(acc::kStatic, "add", "(II)I", code_of({op::iload_0, op::iload_1, op::iadd, op::ireturn}, 2));
  b.method(acc::kPublic | acc::kNative, "nat", "()V", nullptr);
  return b.build();
}

}  // namespace

TEST_CASE("descriptors") {
  CHECK(is_valid_field_descriptor("I"));
  CHECK(is_valid_field_descriptor("[[J"));
  CHECK(is_valid_field_descriptor("Ljava/lang/String;"));
  CHECK(is_valid_field_descriptor("[Ljava/lang/Object;"));
  CHECK_FALSE(is_valid_field_descriptor("V"));
  CHECK_FALSE(is_valid_field_descriptor("L;"));
  CHECK_FALSE(is_valid_field_descriptor("Ljava//String;"));
  CHECK_FALSE(is_valid_field_descriptor("Ljava/lang/String"));
  CHECK_FALSE(is_valid_field_descriptor("II"));
  CHECK_FALSE(is_valid_field_descriptor(""));

  auto md = parse_method_descriptor("(IJ[Ljava/lang/String;Z)V");
  REQUIRE(md);
  CHECK(md->params.size() == 4);
  CHECK(md->params[2] == "[Ljava/lang/String;");
  CHECK(md->arg_slots == 5);
  CHECK(md->ret == "V");
  CHECK(parse_method_descriptor("()[I")->ret == "[I");
  CHECK_FALSE(parse_method_descriptor("(V)V"));
  CHECK_FALSE(parse_method_descriptor("()"));
  CHECK_FALSE(parse_method_descriptor("(I"));
  CHECK_FALSE(parse_method_descriptor("()VV"));

  CHECK(is_valid_class_name("java/lang/Object"));
  CHECK(is_valid_class_name("[I"));
  CHECK_FALSE(is_valid_class_name("java.lang.Object"));
  CHECK_FALSE(is_valid_class_name("/a"));
  CHECK(is_valid_member_name("<init>", true));
  CHECK(is_valid_member_name("<init>", false));  // legal for fields (JVMS 4.2.2)
  CHECK_FALSE(is_valid_member_name("a;b", false));
  CHECK_FALSE(is_valid_member_name("a<b", true));
}

TEST_CASE("opcode table") {
  CHECK(opcode_name(op::invokevirtual) == "invokevirtual");
  CHECK(opcode_name(op::goto_) == "goto");
  CHECK(opcode_name(0xcb) == "<invalid 0xcb>");
  std::vector<uint8_t> code{op::iconst_0, op::bipush, 5, op::sipush, 1, 2};
  CHECK(instruction_length(code, 0) == 1);
  CHECK(instruction_length(code, 1) == 2);
  CHECK(instruction_length(code, 3) == 3);
  CHECK(instruction_length({code.data(), 4}, 3) == 0);  // truncated

  // tableswitch at pc 1: 2 bytes of padding, default, low=0, high=1, 2 offsets.
  std::vector<uint8_t> ts{op::nop, op::tableswitch, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0};
  CHECK(instruction_length(ts, 1) == 23);
  // lookupswitch with no pairs at pc 1: padding, default, npairs = 0.
  std::vector<uint8_t> ls{op::nop, op::lookupswitch, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  CHECK(instruction_length(ls, 1) == 11);
  std::vector<uint8_t> wide{op::wide, op::iinc, 1, 0, 0, 5};
  CHECK(instruction_length(wide, 0) == 6);
  std::vector<uint8_t> bad_wide{op::wide, op::iadd, 0, 0};
  CHECK(instruction_length(bad_wide, 0) == 0);
}

TEST_CASE("parse a valid class") {
  ClassFile cf = parse(sample_class());
  CHECK(cf.major_version == 65);
  CHECK(cf.this_class == "demo/Sample");
  CHECK(cf.super_class == "java/lang/Object");
  REQUIRE(cf.fields.size() == 3);
  CHECK(cf.fields[0].name == "count");
  CHECK(cf.fields[0].constant_value == 0);
  CHECK(cf.cp.long_value(cf.fields[1].constant_value) == 1234567890123LL);
  CHECK(cf.cp.string_value(cf.fields[2].constant_value) == "hello");
  REQUIRE(cf.methods.size() == 3);
  const MethodInfo* add = cf.find_method("add", "(II)I");
  REQUIRE(add);
  REQUIRE(add->code);
  CHECK(add->code->code == std::vector<uint8_t>{op::iload_0, op::iload_1, op::iadd, op::ireturn});
  CHECK(add->code->max_locals == 2);
  const MethodInfo* nat = cf.find_method("nat", "()V");
  REQUIRE(nat);
  CHECK_FALSE(nat->code);
}

TEST_CASE("every constant pool tag") {
  ClassBuilder b("AllTags");
  uint16_t i = b.integer(-7);
  uint16_t f = b.raw_constant({4, 0x3f, 0x80, 0, 0});  // 1.0f
  uint16_t l = b.long_(-1);
  uint16_t d = b.raw_constant({6, 0x3f, 0xf0, 0, 0, 0, 0, 0, 0});  // 1.0
  b.raw_constant({});  // second slot of the double: the builder must skip it
  uint16_t fr = b.fieldref("AllTags", "x", "I");
  uint16_t mr = b.methodref("AllTags", "m", "()V");
  uint16_t imr = b.imethodref("java/lang/Runnable", "run", "()V");
  uint16_t mt_desc = b.utf8("(I)J");
  std::vector<uint8_t> mt{16};
  ClassBuilder::put2(mt, mt_desc);
  uint16_t mtype = b.raw_constant(mt);
  std::vector<uint8_t> mh{15, 6};  // REF_invokeStatic
  ClassBuilder::put2(mh, mr);
  uint16_t mhandle = b.raw_constant(mh);
  uint16_t nt_field = b.name_and_type("c", "I");
  uint16_t nt_meth = b.name_and_type("run", "()Ljava/lang/Runnable;");
  std::vector<uint8_t> dyn{17, 0, 0};
  ClassBuilder::put2(dyn, nt_field);
  uint16_t dynamic = b.raw_constant(dyn);
  std::vector<uint8_t> indy{18, 0, 0};
  ClassBuilder::put2(indy, nt_meth);
  uint16_t invokedynamic = b.raw_constant(indy);
  std::vector<uint8_t> mod{19};
  ClassBuilder::put2(mod, b.utf8("my.module"));
  uint16_t module = b.raw_constant(mod);
  std::vector<uint8_t> pkg{20};
  ClassBuilder::put2(pkg, b.utf8("my/pkg"));
  uint16_t package = b.raw_constant(pkg);
  std::vector<uint8_t> bsm;
  ClassBuilder::put2(bsm, 1);        // one bootstrap method
  ClassBuilder::put2(bsm, mhandle);  // its handle
  ClassBuilder::put2(bsm, 1);        // one argument
  ClassBuilder::put2(bsm, mtype);
  b.attribute("BootstrapMethods", bsm);

  // The builder's raw_constant does not know about two-slot entries; the
  // explicit empty raw_constant above reserved the index without bytes.
  ClassFile cf = parse(b.build());
  CHECK(cf.cp.integer(i) == -7);
  CHECK(cf.cp.tag(f) == CpTag::Float);
  CHECK(cf.cp.at(f).bits == 0x3f800000u);
  CHECK(cf.cp.long_value(l) == -1);
  CHECK(cf.cp.tag(d) == CpTag::Double);
  CHECK(cf.cp.at(d).bits == 0x3ff0000000000000ull);
  CHECK(cf.cp.tag(static_cast<uint16_t>(d + 1)) == CpTag::Unusable);
  CHECK(cf.cp.member_ref(fr).name == "x");
  CHECK(cf.cp.member_ref(mr).descriptor == "()V");
  CHECK(cf.cp.member_ref(imr).class_name == "java/lang/Runnable");
  CHECK(cf.cp.tag(mtype) == CpTag::MethodType);
  CHECK(cf.cp.at(mhandle).a == 6);
  CHECK(cf.cp.tag(dynamic) == CpTag::Dynamic);
  CHECK(cf.cp.tag(invokedynamic) == CpTag::InvokeDynamic);
  CHECK(cf.cp.tag(module) == CpTag::Module);
  CHECK(cf.cp.tag(package) == CpTag::Package);
  CHECK_THROWS_AS(cf.cp.integer(l), ClassFormatError);
  CHECK_THROWS_AS(cf.cp.utf8(0), ClassFormatError);
}

TEST_CASE("modified UTF-8 decoding") {
  // "a", U+00E9 (2 bytes), NUL as C0 80, U+20AC (3 bytes)
  std::string s = "a\xc3\xa9\xc0\x80\xe2\x82\xac";
  CHECK(decode_modified_utf8(s) == std::u16string{u'a', u'é', u'\0', u'€'});
}

TEST_CASE("exception tables are parsed") {
  ClassBuilder b("Handlers");
  ClassBuilder::Code c = code_of({op::iconst_0, op::pop, op::return_, op::pop, op::return_}, 1);
  c.handlers.push_back({0, 2, 3, b.cls("java/lang/Throwable")});
  c.handlers.push_back({0, 3, 3, 0});
  b.method(acc::kStatic, "f", "()V", c);
  ClassFile cf = parse(b.build());
  const auto& table = cf.find_method("f", "()V")->code->exception_table;
  REQUIRE(table.size() == 2);
  CHECK(table[0].end_pc == 2);
  CHECK(table[0].handler_pc == 3);
  CHECK(cf.cp.class_name(table[0].catch_type) == "java/lang/Throwable");
  CHECK(table[1].catch_type == 0);
}

TEST_CASE("malformed: header") {
  auto bytes = sample_class();
  auto bad = bytes;
  bad[0] = 0xCB;
  CHECK(contains(parse_error(bad), "bad magic number"));

  bad = bytes;
  bad[6] = 0;
  bad[7] = 70;  // major 70
  CHECK(contains(parse_error(bad), "unsupported class file version 70.0"));

  bad = bytes;
  bad[4] = bad[5] = 0xff;  // preview minor version
  CHECK(contains(parse_error(bad), "preview"));

  bad = bytes;
  bad.push_back(0);
  CHECK(contains(parse_error(bad), "unexpected bytes after the end"));

  CHECK(contains(parse_error({}), "truncated"));
}

TEST_CASE("malformed: every truncation is rejected cleanly") {
  auto bytes = sample_class();
  for (size_t n = 0; n < bytes.size(); ++n) {
    std::vector<uint8_t> prefix(bytes.begin(), bytes.begin() + static_cast<long>(n));
    CAPTURE(n);
    CHECK(contains(parse_error(prefix), "truncated"));
  }
}

TEST_CASE("malformed: random corruption never crashes") {
  auto bytes = sample_class();
  std::mt19937 rng(12345);
  int rejected = 0;
  for (int trial = 0; trial < 3000; ++trial) {
    auto bad = bytes;
    int flips = 1 + static_cast<int>(rng() % 4);
    for (int k = 0; k < flips; ++k) bad[rng() % bad.size()] = static_cast<uint8_t>(rng());
    try {
      parse(bad);
    } catch (const ClassFormatError&) {
      ++rejected;
    }
  }
  CHECK(rejected > 1000);  // most corruptions are caught; none may crash
}

TEST_CASE("malformed: constant pool") {
  {
    ClassBuilder b("BadTag");
    b.raw_constant({2, 0, 0});  // tag 2 does not exist
    CHECK(contains(parse_error(b.build()), "invalid constant pool tag 2"));
  }
  {
    ClassBuilder b("BadRef");
    b.raw_constant({7, 0x7f, 0x00});  // Class -> #32512
    CHECK(contains(parse_error(b.build()), "which is not a CONSTANT_Utf8"));
  }
  {
    ClassBuilder b("BadKind");
    uint16_t i = b.integer(3);
    std::vector<uint8_t> e{8};  // String -> Integer
    ClassBuilder::put2(e, i);
    b.raw_constant(e);
    CHECK(contains(parse_error(b.build()), "(CONSTANT_String) refers to #" + std::to_string(i)));
  }
  {
    ClassBuilder b("BadUtf");
    b.raw_constant({1, 0, 2, 0xc3, 0x28});
    CHECK(contains(parse_error(b.build()), "malformed modified UTF-8"));
  }
  {
    ClassBuilder b("Bad.Name");
    CHECK(contains(parse_error(b.build()), "invalid class name 'Bad.Name'"));
  }
  {
    ClassBuilder b("BadDesc");
    b.fieldref("BadDesc", "f", "Q");
    CHECK(contains(parse_error(b.build()), "invalid field descriptor 'Q'"));
  }
  {
    ClassBuilder b("BadHandle");
    uint16_t fr = b.fieldref("BadHandle", "f", "I");
    std::vector<uint8_t> mh{15, 6};  // invokeStatic must point at a method
    ClassBuilder::put2(mh, fr);
    b.raw_constant(mh);
    CHECK(contains(parse_error(b.build()), "wrong kind of member reference"));
  }
  {
    ClassBuilder b("NoBootstrap");
    uint16_t nt = b.name_and_type("run", "()V");
    std::vector<uint8_t> indy{18, 0, 0};
    ClassBuilder::put2(indy, nt);
    b.raw_constant(indy);
    CHECK(contains(parse_error(b.build()), "BootstrapMethods attribute has 0"));
  }
}

TEST_CASE("malformed: members") {
  {
    ClassBuilder b("DupField");
    b.field(0, "x", "I");
    b.field(0, "x", "I");
    CHECK(contains(parse_error(b.build()), "duplicate field x"));
  }
  {
    ClassBuilder b("WrongConst");
    b.field(acc::kStatic | acc::kFinal, "x", "I", b.string("nope"));
    CHECK(contains(parse_error(b.build()), "not a CONSTANT_Integer"));
  }
  {
    ClassBuilder b("NoCode");
    b.method(acc::kStatic, "f", "()V", nullptr);
    CHECK(contains(parse_error(b.build()), "method f()V has no Code attribute"));
  }
  {
    ClassBuilder b("AbstractCode");
    b.access |= acc::kAbstract;
    b.method(acc::kAbstract, "f", "()V", code_of({op::return_}));
    CHECK(contains(parse_error(b.build()), "abstract or native but has a Code attribute"));
  }
  {
    ClassBuilder b("FewLocals");
    b.method(acc::kStatic, "f", "(JI)V", code_of({op::return_}, 2));
    CHECK(contains(parse_error(b.build()), "max_locals 2 is smaller than the 3 slots"));
  }
  {
    ClassBuilder b("StaticInit");
    b.method(acc::kStatic, "<init>", "()V", code_of({op::return_}));
    CHECK(contains(parse_error(b.build()), "<init> must not be static"));
  }
  {
    ClassBuilder b("FinalAbstract");
    b.access |= acc::kFinal | acc::kAbstract;
    CHECK(contains(parse_error(b.build()), "both final and abstract"));
  }
}

TEST_CASE("malformed: bytecode") {
  auto err = [](std::vector<uint8_t> code, uint16_t locals = 4) {
    ClassBuilder b("Code");
    b.method(acc::kStatic, "f", "()V", code_of(std::move(code), locals));
    return parse_error(b.build());
  };
  CHECK(contains(err({}), "code_length 0"));
  CHECK(contains(err({op::nop, 0xcb}), "bytecode offset 1: invalid opcode 0xcb"));
  CHECK(contains(err({op::bipush}), "bytecode offset 0: malformed or truncated bipush"));
  CHECK(contains(err({op::goto_, 0, 2, op::return_}), "branch target 2 is not the start of an instruction"));
  CHECK(contains(err({op::goto_, 0xff, 0xf0}), "branch target -16"));
  CHECK(contains(err({op::iload, 9, op::return_}, 4), "local variable 9 out of range"));
  CHECK(contains(err({op::lload_0, op::lstore, 3, op::return_}, 4), "local variable 3 out of range"));
  CHECK(contains(err({op::newarray, 3, op::return_}), "invalid element type 3"));
  CHECK(contains(err({op::wide, op::iadd, 0, 0}), "malformed or truncated wide"));

  // An ldc of a Methodref is invalid; so is getfield of a Class.
  ClassBuilder b("Code");
  uint16_t mr = b.methodref("Code", "f", "()V");
  b.method(acc::kStatic, "f", "()V", code_of({op::ldc, static_cast<uint8_t>(mr), op::return_}));
  CHECK(contains(parse_error(b.build()), "ldc operand #" + std::to_string(mr) + " is a CONSTANT_Methodref"));

  // lookupswitch keys must be sorted.
  std::vector<uint8_t> ls{op::lookupswitch, 0, 0, 0, 0, 0, 0, 20, 0, 0, 0, 2,
                          0, 0, 0, 5, 0, 0, 0, 20, 0, 0, 0, 1, 0, 0, 0, 20, op::return_};
  CHECK(contains(err(ls), "lookupswitch keys are not sorted"));

  ClassBuilder h("Handler");
  ClassBuilder::Code c = code_of({op::iconst_0, op::pop, op::return_});
  c.handlers.push_back({1, 1, 2, 0});
  h.method(acc::kStatic, "f", "()V", c);
  CHECK(contains(parse_error(h.build()), "exception table entry 0 has an invalid pc range"));
}

TEST_CASE("every minilib class parses") {
  namespace fs = std::filesystem;
  int count = 0;
  for (const auto& entry : fs::recursive_directory_iterator(MINIJVM_DEFAULT_MINILIB)) {
    if (entry.path().extension() != ".class") continue;
    std::ifstream in(entry.path(), std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CAPTURE(entry.path().string());
    ClassFile cf = parse_class_file(bytes, entry.path().string());
    CHECK(cf.major_version == 65);
    ++count;
  }
  CHECK(count >= 11);
}
