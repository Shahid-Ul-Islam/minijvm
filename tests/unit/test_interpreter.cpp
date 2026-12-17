#include <doctest.h>

#include <functional>
#include <limits>

#include "class_builder.h"
#include "classfile/opcodes.h"
#include "interp/interpreter.h"
#include "runtime/vm.h"
#include "util/error.h"

using namespace minijvm;
using minijvm::test::ClassBuilder;

namespace {

uint8_t hi(uint16_t v) { return static_cast<uint8_t>(v >> 8); }
uint8_t lo(uint16_t v) { return static_cast<uint8_t>(v); }

// Bytecode assembler with 2- and 4-byte operands and labels.
struct Asm {
  std::vector<uint8_t> b;
  Asm& operator()(std::initializer_list<int> bytes) {
    for (int x : bytes) b.push_back(static_cast<uint8_t>(x));
    return *this;
  }
  Asm& u2(uint16_t v) { return (*this)({hi(v), lo(v)}); }
  Asm& s4(int32_t v) {
    auto u = static_cast<uint32_t>(v);
    return (*this)({static_cast<int>(u >> 24) & 0xff, static_cast<int>(u >> 16) & 0xff,
                    static_cast<int>(u >> 8) & 0xff, static_cast<int>(u) & 0xff});
  }
  Asm& op_u2(uint8_t opc, uint16_t idx) { return (*this)({opc}).u2(idx); }
  uint32_t pc() const { return static_cast<uint32_t>(b.size()); }
  ClassBuilder::Code code(uint16_t max_locals = 8, uint16_t max_stack = 16) const {
    ClassBuilder::Code c;
    c.bytes = b;
    c.max_locals = max_locals;
    c.max_stack = max_stack;
    return c;
  }
};

struct Machine {
  Machine(size_t heap = size_t{32} << 20, size_t stack_slots = 1 << 16)
      : vm(options(heap)), thread(vm, stack_slots, stack_slots / 8) {
    auto src = std::make_unique<MemorySource>();
    source = src.get();
    vm.add_source(std::move(src));
    register_builtin_natives(vm);
  }
  static VmOptions options(size_t heap) {
    VmOptions o;
    o.heap_limit = heap;
    return o;
  }
  void add(ClassBuilder& b, const std::string& name) { source->add(name, b.build()); }

  // Initialises the class and calls a static method.
  Slot call(const std::string& cls, const std::string& name, const std::string& desc, std::vector<Slot> args = {}) {
    Class* c = vm.load_class(cls);
    initialize_class(thread, c);
    Method* m = c->declared_method(name, desc);
    REQUIRE(m);
    return invoke_method(thread, m, args.data());
  }
  int32_t call_i(const std::string& cls, const std::string& name, const std::string& desc, std::vector<Slot> args = {}) {
    return call(cls, name, desc, std::move(args)).i;
  }

  Vm vm;
  Thread thread;
  MemorySource* source;
};

// One-method class "T" with static method f of the given descriptor.
int64_t run_static(const std::string& desc, const Asm& a, std::vector<Slot> args = {}, uint16_t max_locals = 8) {
  Machine m;
  ClassBuilder b("T");
  b.method(acc::kPublic | acc::kStatic, "f", desc, a.code(max_locals));
  m.add(b, "T");
  Slot r = m.call("T", "f", desc, std::move(args));
  return desc.back() == 'J' ? r.j : r.i;
}

template <class F>
std::string java_exception(F&& f) {
  try {
    f();
  } catch (const JavaException& e) {
    return e.java_string();
  }
  return "";
}

template <class F>
std::string vm_error(F&& f) {
  try {
    f();
  } catch (const VmError& e) {
    return e.what();
  }
  return "";
}

bool contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

}  // namespace

TEST_CASE("int arithmetic wraps like Java") {
  auto binop = [](uint8_t opc, int32_t x, int32_t y) {
    return static_cast<int32_t>(run_static("(II)I", Asm()({op::iload_0, op::iload_1, opc, op::ireturn}),
                                           {slot_i(x), slot_i(y)}));
  };
  const int32_t kMin = std::numeric_limits<int32_t>::min();
  const int32_t kMax = std::numeric_limits<int32_t>::max();
  CHECK(binop(op::iadd, kMax, 1) == kMin);
  CHECK(binop(op::isub, kMin, 1) == kMax);
  CHECK(binop(op::imul, 65536, 65536) == 0);
  CHECK(binop(op::imul, kMax, 2) == -2);
  CHECK(binop(op::idiv, -7, 2) == -3);
  CHECK(binop(op::irem, -7, 2) == -1);
  CHECK(binop(op::irem, 7, -2) == 1);
  CHECK(binop(op::idiv, kMin, -1) == kMin);
  CHECK(binop(op::irem, kMin, -1) == 0);
  CHECK(binop(op::ishl, 1, 33) == 2);  // shift distance masked to 5 bits
  CHECK(binop(op::ishr, -16, 2) == -4);
  CHECK(binop(op::iushr, -1, 28) == 15);
  CHECK(binop(op::iand, 0b1100, 0b1010) == 0b1000);
  CHECK(binop(op::ior, 0b1100, 0b1010) == 0b1110);
  CHECK(binop(op::ixor, 0b1100, 0b1010) == 0b0110);
  CHECK(run_static("(I)I", Asm()({op::iload_0, op::ineg, op::ireturn}), {slot_i(kMin)}) == kMin);

  auto conv = [](uint8_t opc, int32_t x) {
    return static_cast<int32_t>(run_static("(I)I", Asm()({op::iload_0, opc, op::ireturn}), {slot_i(x)}));
  };
  CHECK(conv(op::i2b, 200) == -56);
  CHECK(conv(op::i2c, -1) == 65535);
  CHECK(conv(op::i2s, 40000) == -25536);
  CHECK(run_static("()I", Asm()({op::bipush, 0xf6, op::ireturn})) == -10);
  CHECK(run_static("()I", Asm()({op::sipush, 0x80, 0x00, op::ireturn})) == -32768);
  CHECK(run_static("(I)I", Asm()({op::iinc, 0, 0xff, op::iload_0, op::ireturn}), {slot_i(5)}) == 4);
  CHECK(run_static("(I)I", Asm()({op::wide, op::iinc, 0, 0, 0x03, 0xe8, op::iload_0, op::ireturn}), {slot_i(5)}) == 1005);
}

TEST_CASE("long arithmetic, comparisons and conversions") {
  auto binop = [](uint8_t opc, int64_t x, int64_t y) {
    return run_static("(JJ)J", Asm()({op::lload_0, op::lload_2, opc, op::lreturn}), {slot_j(x), {}, slot_j(y), {}});
  };
  const int64_t kMin = std::numeric_limits<int64_t>::min();
  const int64_t kMax = std::numeric_limits<int64_t>::max();
  CHECK(binop(op::ladd, kMax, 1) == kMin);
  CHECK(binop(op::lmul, kMax, kMax) == 1);
  CHECK(binop(op::ldiv, kMin, -1) == kMin);
  CHECK(binop(op::lrem, kMin, -1) == 0);
  CHECK(binop(op::lrem, -9, 4) == -1);
  CHECK(binop(op::land, 0xff00, 0x0ff0) == 0x0f00);
  auto shift = [](uint8_t opc, int64_t x, int32_t s) {
    return run_static("(JI)J", Asm()({op::lload_0, op::iload_2, opc, op::lreturn}), {slot_j(x), {}, slot_i(s)});
  };
  CHECK(shift(op::lshl, 1, 65) == 2);
  CHECK(shift(op::lshr, -256, 4) == -16);
  CHECK(shift(op::lushr, -1, 60) == 15);
  auto cmp = [](int64_t x, int64_t y) {
    return run_static("(JJ)I", Asm()({op::lload_0, op::lload_2, op::lcmp, op::ireturn}), {slot_j(x), {}, slot_j(y), {}});
  };
  CHECK(cmp(1, 2) == -1);
  CHECK(cmp(kMin, kMin) == 0);
  CHECK(cmp(kMax, kMin) == 1);
  CHECK(run_static("(J)I", Asm()({op::lload_0, op::l2i, op::ireturn}), {slot_j(0x1'8000'0001LL), {}}) ==
        static_cast<int32_t>(0x80000001u));
  CHECK(run_static("(I)J", Asm()({op::iload_0, op::i2l, op::lreturn}), {slot_i(-3)}) == -3);
  CHECK(run_static("()J", Asm()({op::lconst_1, op::lneg, op::lreturn})) == -1);
}

TEST_CASE("division by zero") {
  Machine m;
  ClassBuilder b("T");
  b.method(acc::kStatic, "f", "(II)I", Asm()({op::iload_0, op::iload_1, op::idiv, op::ireturn}).code());
  b.method(acc::kStatic, "g", "(JJ)J", Asm()({op::lload_0, op::lload_2, op::lrem, op::lreturn}).code());
  m.add(b, "T");
  CHECK(java_exception([&] { m.call("T", "f", "(II)I", {slot_i(1), slot_i(0)}); }) ==
        "java.lang.ArithmeticException: / by zero");
  CHECK(java_exception([&] { m.call("T", "g", "(JJ)J", {slot_j(1), {}, slot_j(0), {}}); }) ==
        "java.lang.ArithmeticException: / by zero");
  CHECK(m.thread.frames.empty());  // unwound
}

TEST_CASE("loops and branches") {
  // int sum = 0; for (int i = 1; i <= n; i++) sum += i; return sum;
  Asm a;
  a({op::iconst_0, op::istore_1, op::iconst_1, op::istore_2});
  uint32_t loop = a.pc();
  a({op::iload_2, op::iload_0});
  uint32_t jump = a.pc();
  a({op::if_icmpgt, 0, 0});
  a({op::iload_1, op::iload_2, op::iadd, op::istore_1, op::iinc, 2, 1});
  uint32_t back = a.pc();
  a({op::goto_}).u2(static_cast<uint16_t>(static_cast<int16_t>(loop - back)));
  uint32_t end = a.pc();
  a({op::iload_1, op::ireturn});
  a.b[jump + 1] = hi(static_cast<uint16_t>(end - jump));
  a.b[jump + 2] = lo(static_cast<uint16_t>(end - jump));
  CHECK(run_static("(I)I", a, {slot_i(100)}) == 5050);
  CHECK(run_static("(I)I", a, {slot_i(0)}) == 0);
}

TEST_CASE("tableswitch and lookupswitch") {
  // switch (x) { case 1: return 10; case 2: return 20; case 3: return 30; default: return -1; }
  Asm t;
  t({op::iload_0, op::tableswitch, 0, 0});  // pad to 4
  uint32_t base = 0;                         // offsets are relative to the tableswitch at pc 1
  t.s4(0).s4(1).s4(3).s4(0).s4(0).s4(0);
  uint32_t c1 = t.pc();
  t({op::bipush, 10, op::ireturn});
  uint32_t c2 = t.pc();
  t({op::bipush, 20, op::ireturn});
  uint32_t c3 = t.pc();
  t({op::bipush, 30, op::ireturn});
  uint32_t dflt = t.pc();
  t({op::iconst_m1, op::ireturn});
  auto patch = [&](Asm& a, uint32_t at, uint32_t target) {
    int32_t off = static_cast<int32_t>(target) - 1;
    for (int k = 0; k < 4; ++k) a.b[at + k] = static_cast<uint8_t>(static_cast<uint32_t>(off) >> (24 - 8 * k));
  };
  (void)base;
  patch(t, 4, dflt);
  patch(t, 16, c1);
  patch(t, 20, c2);
  patch(t, 24, c3);
  for (auto [in, out] : std::vector<std::pair<int, int>>{{1, 10}, {2, 20}, {3, 30}, {0, -1}, {4, -1}, {-5, -1}}) {
    CAPTURE(in);
    CHECK(run_static("(I)I", t, {slot_i(in)}) == out);
  }

  // switch (x) { case -100: return 1; case 7: return 2; case 1000000: return 3; default: return 0; }
  Asm l;
  l({op::iload_0, op::lookupswitch, 0, 0});
  l.s4(0).s4(3).s4(-100).s4(0).s4(7).s4(0).s4(1000000).s4(0);
  uint32_t r1 = l.pc();
  l({op::iconst_1, op::ireturn});
  uint32_t r2 = l.pc();
  l({op::iconst_2, op::ireturn});
  uint32_t r3 = l.pc();
  l({op::iconst_3, op::ireturn});
  uint32_t rd = l.pc();
  l({op::iconst_0, op::ireturn});
  patch(l, 4, rd);
  patch(l, 16, r1);
  patch(l, 24, r2);
  patch(l, 32, r3);
  for (auto [in, out] : std::vector<std::pair<int, int>>{{-100, 1}, {7, 2}, {1000000, 3}, {8, 0}, {-101, 0}}) {
    CAPTURE(in);
    CHECK(run_static("(I)I", l, {slot_i(in)}) == out);
  }
}

TEST_CASE("static initialisation order") {
  Machine m;
  // Log.v records initialisation order as decimal digits.
  ClassBuilder log("Log");
  log.field(acc::kStatic | acc::kPublic, "v", "I");
  m.add(log, "Log");
  auto record = [](ClassBuilder& b, int digit) {
    uint16_t v = b.fieldref("Log", "v", "I");
    return Asm()
        .op_u2(op::getstatic, v)({op::bipush, 10, op::imul, op::bipush, digit, op::iadd})
        .op_u2(op::putstatic, v)({op::return_})
        .code();
  };
  ClassBuilder a("A");
  a.field(acc::kStatic, "x", "I");
  a.field(acc::kStatic | acc::kFinal, "K", "I", a.integer(77));
  a.field(acc::kStatic | acc::kFinal, "S", "Ljava/lang/String;", a.string("const"));
  a.method(acc::kStatic, "<clinit>", "()V", record(a, 1));
  m.add(a, "A");
  ClassBuilder b("B", "A");
  b.field(acc::kStatic, "y", "I");
  b.method(acc::kStatic, "<clinit>", "()V", record(b, 2));
  m.add(b, "B");
  ClassBuilder c("C", "B");
  c.method(acc::kStatic, "<clinit>", "()V", record(c, 3));
  m.add(c, "C");
  ClassBuilder t("T");
  // Reading B.x (declared in A) initialises only A.
  t.method(acc::kStatic, "readInherited", "()I", Asm().op_u2(op::getstatic, t.fieldref("B", "x", "I"))({op::ireturn}).code());
  t.method(acc::kStatic, "newC", "()V", Asm().op_u2(op::new_, t.cls("C"))({op::pop, op::return_}).code());
  t.method(acc::kStatic, "log", "()I", Asm().op_u2(op::getstatic, t.fieldref("Log", "v", "I"))({op::ireturn}).code());
  t.method(acc::kStatic, "constK", "()I", Asm().op_u2(op::getstatic, t.fieldref("A", "K", "I"))({op::ireturn}).code());
  m.add(t, "T");

  m.call("T", "readInherited", "()I");
  CHECK(m.call_i("T", "log", "()I") == 1);
  CHECK(m.vm.load_class("B")->state == InitState::Linked);
  m.call("T", "newC", "()V");  // B then C; A is already done
  CHECK(m.call_i("T", "log", "()I") == 123);
  m.call("T", "newC", "()V");
  CHECK(m.call_i("T", "log", "()I") == 123);  // only once
  CHECK(m.call_i("T", "constK", "()I") == 77);
  Class* ca = m.vm.load_class("A");
  CHECK(m.vm.string_utf8(ca->statics[ca->declared_field("S", "Ljava/lang/String;")->offset].ref) == "const");
}

TEST_CASE("exception in <clinit> becomes ExceptionInInitializerError") {
  Machine m;
  ClassBuilder bad("Bad");
  bad.field(acc::kStatic, "x", "I");
  bad.method(acc::kStatic, "<clinit>", "()V",
             Asm()({op::iconst_1, op::iconst_0, op::idiv}).op_u2(op::putstatic, bad.fieldref("Bad", "x", "I"))({op::return_}).code());
  m.add(bad, "Bad");
  ClassBuilder t("T");
  t.method(acc::kStatic, "f", "()I", Asm().op_u2(op::getstatic, t.fieldref("Bad", "x", "I"))({op::ireturn}).code());
  m.add(t, "T");
  try {
    m.call("T", "f", "()I");
    FAIL("expected an exception");
  } catch (const JavaException& e) {
    CHECK(e.java_string() == "java.lang.ExceptionInInitializerError");
    REQUIRE(e.cause);
    CHECK(e.cause->java_string() == "java.lang.ArithmeticException: / by zero");
    CHECK(e.cause->stack_trace.at(0) == "Bad.<clinit>(Unknown Source)");
  }
  CHECK(java_exception([&] { m.call("T", "f", "()I"); }) == "java.lang.NoClassDefFoundError: Could not initialize class Bad");
}

TEST_CASE("objects, fields and dispatch") {
  Machine m;
  uint16_t obj_init;
  // class P { byte b; boolean z; char c; short s; long l; int v() { return 1; } int w() { return v() * 10; } }
  ClassBuilder p("P");
  for (auto [n, d] : std::vector<std::pair<const char*, const char*>>{{"b", "B"}, {"z", "Z"}, {"c", "C"}, {"s", "S"}, {"l", "J"}}) {
    p.field(0, n, d);
  }
  obj_init = p.methodref("java/lang/Object", "<init>", "()V");
  p.method(0, "<init>", "()V", Asm()({op::aload_0}).op_u2(op::invokespecial, obj_init)({op::return_}).code());
  p.method(0, "v", "()I", Asm()({op::iconst_1, op::ireturn}).code());
  p.method(0, "w", "()I", Asm()({op::aload_0}).op_u2(op::invokevirtual, p.methodref("P", "v", "()I"))({op::bipush, 10, op::imul, op::ireturn}).code());
  m.add(p, "P");
  // class Q extends P { int v() { return 2 + super.v(); } }
  ClassBuilder q("Q", "P");
  q.method(0, "<init>", "()V", Asm()({op::aload_0}).op_u2(op::invokespecial, q.methodref("P", "<init>", "()V"))({op::return_}).code());
  q.method(0, "v", "()I", Asm()({op::iconst_2, op::aload_0}).op_u2(op::invokespecial, q.methodref("P", "v", "()I"))({op::iadd, op::ireturn}).code());
  m.add(q, "Q");

  ClassBuilder t("T");
  auto make = [&](const char* cls) {
    return Asm().op_u2(op::new_, t.cls(cls))({op::dup}).op_u2(op::invokespecial, t.methodref(cls, "<init>", "()V"));
  };
  // new Q().w() == (2 + 1) * 10
  t.method(acc::kStatic, "dispatch", "()I", make("Q").op_u2(op::invokevirtual, t.methodref("P", "w", "()I"))({op::ireturn}).code());
  // Field stores narrow: b = 200 -> -56, z = 3 -> 1, c = -1 -> 65535, s = 40000 -> -25536.
  auto store_load = [&](const char* name, const char* desc, int value) {
    return make("P")({op::astore_0, op::aload_0}).op_u2(op::sipush, static_cast<uint16_t>(value))
        .op_u2(op::putfield, t.fieldref("P", name, desc))({op::aload_0})
        .op_u2(op::getfield, t.fieldref("P", name, desc))({op::ireturn}).code(2);
  };
  t.method(acc::kStatic, "byteField", "()I", store_load("b", "B", 200));
  t.method(acc::kStatic, "boolField", "()I", store_load("z", "Z", 3));
  t.method(acc::kStatic, "charField", "()I", store_load("c", "C", 0xffff));
  t.method(acc::kStatic, "shortField", "()I", store_load("s", "S", 40000));
  t.method(acc::kStatic, "longField", "()J",
           make("P")({op::astore_0, op::aload_0}).op_u2(op::ldc2_w, t.long_(-5000000000LL))
               .op_u2(op::putfield, t.fieldref("P", "l", "J"))({op::aload_0})
               .op_u2(op::getfield, t.fieldref("P", "l", "J"))({op::lreturn}).code(2));
  t.method(acc::kStatic, "nullField", "()I",
           Asm()({op::aconst_null}).op_u2(op::getfield, t.fieldref("P", "b", "B"))({op::ireturn}).code());
  t.method(acc::kStatic, "nullCall", "()I",
           Asm()({op::aconst_null}).op_u2(op::invokevirtual, t.methodref("P", "v", "()I"))({op::ireturn}).code());
  t.method(acc::kStatic, "missing", "()I",
           Asm()({op::aconst_null}).op_u2(op::invokevirtual, t.methodref("P", "nope", "()I"))({op::ireturn}).code());
  m.add(t, "T");

  CHECK(m.call_i("T", "dispatch", "()I") == 30);
  CHECK(m.call_i("T", "byteField", "()I") == -56);
  CHECK(m.call_i("T", "boolField", "()I") == 1);
  CHECK(m.call_i("T", "charField", "()I") == 65535);
  CHECK(m.call_i("T", "shortField", "()I") == -25536);
  CHECK(m.call("T", "longField", "()J").j == -5000000000LL);
  CHECK(java_exception([&] { m.call("T", "nullField", "()I"); }).starts_with("java.lang.NullPointerException"));
  CHECK(java_exception([&] { m.call("T", "nullCall", "()I"); }).starts_with("java.lang.NullPointerException"));
  CHECK(java_exception([&] { m.call("T", "missing", "()I"); }) == "java.lang.NoSuchMethodError: 'P.nope()I'");
}

TEST_CASE("interface calls") {
  Machine m;
  ClassBuilder shape("Shape");
  shape.access = acc::kPublic | acc::kInterface | acc::kAbstract;
  shape.method(acc::kPublic | acc::kAbstract, "area", "()I", nullptr);
  m.add(shape, "Shape");
  ClassBuilder sq("Square");
  sq.interfaces = {"Shape"};
  sq.method(0, "<init>", "()V", Asm()({op::aload_0}).op_u2(op::invokespecial, sq.methodref("java/lang/Object", "<init>", "()V"))({op::return_}).code());
  sq.method(acc::kPublic, "area", "()I", Asm()({op::bipush, 49, op::ireturn}).code());
  m.add(sq, "Square");
  ClassBuilder t("T");
  t.method(acc::kStatic, "f", "()I",
           Asm().op_u2(op::new_, t.cls("Square"))({op::dup}).op_u2(op::invokespecial, t.methodref("Square", "<init>", "()V"))
               .op_u2(op::invokeinterface, t.imethodref("Shape", "area", "()I"))({1, 0, op::ireturn}).code());
  m.add(t, "T");
  CHECK(m.call_i("T", "f", "()I") == 49);
}

TEST_CASE("arrays") {
  Machine m;
  ClassBuilder t("T");
  // int[] a = new int[n]; a[n-1] = 7; return a[n-1] + a.length;
  t.method(acc::kStatic, "ints", "(I)I",
           Asm()({op::iload_0, op::newarray, 10, op::astore_1, op::aload_1, op::iload_0, op::iconst_1, op::isub,
                  op::bipush, 7, op::iastore, op::aload_1, op::iload_0, op::iconst_1, op::isub, op::iaload, op::aload_1,
                  op::arraylength, op::iadd, op::ireturn}).code());
  // byte[] b = new byte[1]; b[0] = 255; return b[0];  and the same for boolean[] (stores v & 1) and char[].
  auto elem = [](int atype, int value, uint8_t store, uint8_t loadop) {
    return Asm()({op::iconst_1, op::newarray, atype, op::dup, op::iconst_0}).op_u2(op::sipush, static_cast<uint16_t>(value))
        ({store, op::iconst_0, loadop, op::ireturn}).code();
  };
  t.method(acc::kStatic, "bytes", "()I", elem(8, 255, op::bastore, op::baload));
  t.method(acc::kStatic, "bools", "()I", elem(4, 3, op::bastore, op::baload));
  t.method(acc::kStatic, "chars", "()I", elem(5, 0xffff, op::castore, op::caload));
  t.method(acc::kStatic, "shorts", "()I", elem(9, 0x8000, op::sastore, op::saload));
  // new int[3][4][5] -> a[2][3].length
  t.method(acc::kStatic, "multi", "()I",
           Asm()({op::iconst_3, op::iconst_4, op::iconst_5}).op_u2(op::multianewarray, t.cls("[[[I"))({3, op::iconst_2, op::aaload,
                  op::iconst_3, op::aaload, op::arraylength, op::ireturn}).code());
  // Object[] o = new String[1]; o[0] = new Object();
  t.method(acc::kStatic, "store", "()V",
           Asm()({op::iconst_1}).op_u2(op::anewarray, t.cls("java/lang/String"))({op::iconst_0})
               .op_u2(op::new_, t.cls("java/lang/Object"))({op::aastore, op::return_}).code());
  t.method(acc::kStatic, "oob", "(I)I", Asm()({op::iconst_3, op::newarray, 10, op::iload_0, op::iaload, op::ireturn}).code());
  t.method(acc::kStatic, "negative", "()V", Asm()({op::iconst_m1, op::newarray, 10, op::pop, op::return_}).code());
  // (String) new Object()  and  "s" instanceof Object / int[] instanceof Object[]
  t.method(acc::kStatic, "cast", "()V",
           Asm().op_u2(op::new_, t.cls("java/lang/Object")).op_u2(op::checkcast, t.cls("java/lang/String"))({op::pop, op::return_}).code());
  t.method(acc::kStatic, "inst", "()I",
           Asm().op_u2(op::ldc_w, t.string("s")).op_u2(op::instanceof, t.cls("java/lang/Comparable"))
               ({op::iconst_1, op::newarray, 10}).op_u2(op::instanceof, t.cls("[Ljava/lang/Object;"))
               ({op::iconst_2, op::imul, op::iadd})({op::aconst_null}).op_u2(op::instanceof, t.cls("java/lang/Object"))
               ({op::iconst_4, op::imul, op::iadd, op::ireturn}).code());
  m.add(t, "T");

  CHECK(m.call_i("T", "ints", "(I)I", {slot_i(5)}) == 12);
  CHECK(m.call_i("T", "bytes", "()I") == -1);
  CHECK(m.call_i("T", "bools", "()I") == 1);
  CHECK(m.call_i("T", "chars", "()I") == 65535);
  CHECK(m.call_i("T", "shorts", "()I") == -32768);
  CHECK(m.call_i("T", "multi", "()I") == 5);
  CHECK(java_exception([&] { m.call("T", "store", "()V"); }) == "java.lang.ArrayStoreException: java.lang.Object");
  CHECK(java_exception([&] { m.call("T", "oob", "(I)I", {slot_i(3)}); }) ==
        "java.lang.ArrayIndexOutOfBoundsException: Index 3 out of bounds for length 3");
  CHECK(java_exception([&] { m.call("T", "oob", "(I)I", {slot_i(-1)}); }) ==
        "java.lang.ArrayIndexOutOfBoundsException: Index -1 out of bounds for length 3");
  CHECK(java_exception([&] { m.call("T", "negative", "()V"); }) == "java.lang.NegativeArraySizeException: -1");
  CHECK(java_exception([&] { m.call("T", "cast", "()V"); }) ==
        "java.lang.ClassCastException: class java.lang.Object cannot be cast to class java.lang.String");
  CHECK(m.call_i("T", "inst", "()I") == 1);  // String is Comparable; int[] is not Object[]; null is nothing
}

TEST_CASE("unsupported opcodes name the class, method and offset") {
  Machine m;
  ClassBuilder t("T");
  t.method(acc::kStatic, "f", "()I", Asm()({op::nop, op::nop, op::fconst_1, op::f2i, op::ireturn}).code());
  t.method(acc::kStatic, "g", "()V", Asm()({op::aconst_null, op::athrow}).code());
  uint16_t dbl = t.raw_constant({6, 0x3f, 0xf0, 0, 0, 0, 0, 0, 0});
  t.raw_constant({});  // second slot of the double
  t.method(acc::kStatic, "h", "()V", Asm().op_u2(op::ldc2_w, dbl)({op::pop2, op::return_}).code());
  m.add(t, "T");
  std::string e = vm_error([&] { m.call("T", "f", "()I"); });
  CHECK(contains(e, "opcode 0x0c (fconst_1) in T.f()I at bytecode offset 2"));
  CHECK(contains(e, "floating point"));
  CHECK(contains(vm_error([&] { m.call("T", "g", "()V"); }), "opcode 0xbf (athrow) in T.g()V at bytecode offset 1"));
  CHECK(contains(vm_error([&] { m.call("T", "h", "()V"); }), "ldc of a CONSTANT_Double in T.h()V at bytecode offset 0"));
}

TEST_CASE("a handler that would run stops the VM") {
  Machine m;
  ClassBuilder t("T");
  ClassBuilder::Code c = Asm()({op::iconst_1, op::iconst_0, op::idiv, op::ireturn, op::iconst_0, op::ireturn}).code();
  c.handlers.push_back({0, 4, 4, t.cls("java/lang/RuntimeException")});
  t.method(acc::kStatic, "f", "()I", c);
  ClassBuilder::Code d = Asm()({op::iconst_1, op::iconst_0, op::idiv, op::ireturn, op::iconst_0, op::ireturn}).code();
  d.handlers.push_back({0, 4, 4, t.cls("java/lang/NullPointerException")});
  t.method(acc::kStatic, "g", "()I", d);
  m.add(t, "T");
  CHECK(contains(vm_error([&] { m.call("T", "f", "()I"); }),
                 "would be caught by a handler for java/lang/RuntimeException in T.f()I"));
  // A handler for an unrelated type does not catch: the exception is uncaught.
  CHECK(java_exception([&] { m.call("T", "g", "()I"); }) == "java.lang.ArithmeticException: / by zero");
}

TEST_CASE("stack overflow and out of memory") {
  {
    Machine m(size_t{32} << 20, 4096);
    ClassBuilder t("T");
    t.method(acc::kStatic, "f", "(I)I", Asm()({op::iload_0}).op_u2(op::invokestatic, t.methodref("T", "f", "(I)I"))({op::ireturn}).code());
    m.add(t, "T");
    CHECK(java_exception([&] { m.call("T", "f", "(I)I", {slot_i(0)}); }) == "java.lang.StackOverflowError");
    CHECK(m.thread.frames.empty());
  }
  {
    Machine m(size_t{2} << 20);
    ClassBuilder t("T");
    // while (true) new long[100000];
    t.method(acc::kStatic, "f", "()V", Asm().op_u2(op::ldc_w, t.integer(100000))({op::newarray, 11, op::pop, op::goto_, 0xff, 0xfa}).code());
    m.add(t, "T");
    std::string e = java_exception([&] { m.call("T", "f", "()V"); });
    CHECK(e.starts_with("java.lang.OutOfMemoryError: Java heap space"));
    CHECK(contains(e, "heap limit 2097152 bytes"));
  }
}

TEST_CASE("minilib natives and strings") {
  Machine m;
  ClassBuilder t("T");
  // "hello".length() + "hello".hashCode()
  t.method(acc::kStatic, "f", "()I",
           Asm().op_u2(op::ldc_w, t.string("hello")).op_u2(op::invokevirtual, t.methodref("java/lang/String", "length", "()I"))
               .op_u2(op::ldc_w, t.string("hello")).op_u2(op::invokevirtual, t.methodref("java/lang/String", "hashCode", "()I"))
               ({op::iadd, op::ireturn}).code());
  // Integer.toString(-123).concat("!") interned == "-123!"
  t.method(acc::kStatic, "g", "()I",
           Asm().op_u2(op::sipush, static_cast<uint16_t>(-123)).op_u2(op::invokestatic, t.methodref("java/lang/Integer", "toString", "(I)Ljava/lang/String;"))
               .op_u2(op::ldc_w, t.string("!")).op_u2(op::invokevirtual, t.methodref("java/lang/String", "concat", "(Ljava/lang/String;)Ljava/lang/String;"))
               .op_u2(op::invokevirtual, t.methodref("java/lang/String", "intern", "()Ljava/lang/String;"))
               .op_u2(op::ldc_w, t.string("-123!"))({op::if_acmpne, 0, 5, op::iconst_1, op::ireturn, op::iconst_0, op::ireturn}).code());
  m.add(t, "T");
  CHECK(m.call_i("T", "f", "()I") == 5 + 99162322);
  CHECK(m.call_i("T", "g", "()I") == 1);
}
