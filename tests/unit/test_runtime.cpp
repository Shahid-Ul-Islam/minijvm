#include <doctest.h>

#include "class_builder.h"
#include "classfile/opcodes.h"
#include "runtime/vm.h"
#include "util/error.h"

using namespace minijvm;
using minijvm::test::ClassBuilder;

namespace {

// A Vm whose application classes come from memory.
struct TestVm {
  explicit TestVm(size_t heap = size_t{16} << 20) : vm(options(heap)) {
    auto src = std::make_unique<MemorySource>();
    source = src.get();
    vm.add_source(std::move(src));
  }
  static VmOptions options(size_t heap) {
    VmOptions o;
    o.heap_limit = heap;
    return o;
  }
  void add(ClassBuilder& b, const std::string& name) { source->add(name, b.build()); }

  Vm vm;
  MemorySource* source;
};

std::string java_error(TestVm& t, const std::string& name) {
  try {
    t.vm.load_class(name);
  } catch (const JavaException& e) {
    return e.what();
  }
  return "";
}

ClassBuilder::Code returns() {
  ClassBuilder::Code c;
  c.bytes = {op::return_};
  return c;
}

}  // namespace

TEST_CASE("heap allocation and limits") {
  Heap heap(4096);
  Object* a = heap.allocate(20, nullptr);
  REQUIRE(a);
  CHECK(reinterpret_cast<uintptr_t>(a) % 8 == 0);
  CHECK(heap.used() == 24);  // rounded up to 8
  Object* b = heap.allocate(16, nullptr);
  CHECK(reinterpret_cast<std::byte*>(b) - reinterpret_cast<std::byte*>(a) == 24);
  CHECK(heap.contains(b));
  CHECK(heap.allocate(5000, nullptr) == nullptr);
  while (heap.allocate(64, nullptr)) {
  }
  CHECK(heap.used() <= heap.limit());

  CHECK(Heap::parse_size("64m") == 64u << 20);
  CHECK(Heap::parse_size("2G") == size_t{2} << 30);
  CHECK(Heap::parse_size("4096") == 4096);
  CHECK(Heap::parse_size("12x") == 0);
  CHECK(Heap::parse_size("m") == 0);
  CHECK(Heap::parse_size("1mb") == 0);
}

TEST_CASE("minilib bootstrap classes") {
  TestVm t;
  Class* object = t.vm.object_class();
  REQUIRE(object);
  CHECK(object->super == nullptr);
  CHECK(object->instance_size == kObjectHeaderSize);
  Class* string = t.vm.string_class();
  CHECK(string->super == object);
  CHECK(string->declared_field("value", "[C")->offset == 16);
  CHECK(string->declared_field("hash", "I")->offset == 24);
  CHECK(string->instance_size == 32);
  // Object's virtual methods: hashCode, equals, clone, toString.
  CHECK(object->vtable.size() == 4);
  Method* to_string = string->select_virtual("toString", "()Ljava/lang/String;");
  REQUIRE(to_string);
  CHECK(to_string->owner == string);
  CHECK(string->vtable[static_cast<size_t>(to_string->vtable_index)] == to_string);
  CHECK(string->is_assignable_to(t.vm.load_class("java/lang/Comparable")));
}

TEST_CASE("field layout and vtables") {
  TestVm t;
  ClassBuilder a("A");
  a.field(0, "b", "B");
  a.field(0, "x", "I");
  a.field(0, "l", "J");
  a.field(0, "o", "Ljava/lang/Object;");
  a.field(acc::kStatic, "s", "I");
  a.field(0, "c", "C");
  a.method(0, "f", "()V", returns());
  a.method(0, "g", "()V", returns());
  a.method(acc::kStatic, "h", "()V", returns());
  a.method(acc::kPrivate, "p", "()V", returns());
  t.add(a, "A");
  ClassBuilder b("B", "A");
  b.field(0, "y", "I");
  b.method(0, "g", "()V", returns());
  b.method(0, "k", "()V", returns());
  t.add(b, "B");

  Class* ca = t.vm.load_class("A");
  CHECK(ca->declared_field("l", "J")->offset == 16);
  CHECK(ca->declared_field("o", "Ljava/lang/Object;")->offset == 24);
  CHECK(ca->declared_field("x", "I")->offset == 32);
  CHECK(ca->declared_field("c", "C")->offset == 36);
  CHECK(ca->declared_field("b", "B")->offset == 38);
  CHECK(ca->instance_size == 40);
  CHECK(ca->declared_field("s", "I")->offset == 0);  // static slot index
  CHECK(ca->statics.size() == 1);

  Class* cb = t.vm.load_class("B");
  CHECK(cb->declared_field("y", "I")->offset == 40);
  CHECK(cb->instance_size == 48);
  CHECK(cb->find_field("x", "I") == ca->declared_field("x", "I"));

  // A: 4 from Object + f, g. B: g overridden in place, k appended.
  CHECK(ca->vtable.size() == 6);
  CHECK(cb->vtable.size() == 7);
  Method* ag = ca->declared_method("g", "()V");
  Method* bg = cb->declared_method("g", "()V");
  CHECK(bg->vtable_index == ag->vtable_index);
  CHECK(cb->vtable[static_cast<size_t>(ag->vtable_index)] == bg);
  CHECK(cb->vtable[static_cast<size_t>(ca->declared_method("f", "()V")->vtable_index)]->owner == ca);
  CHECK(ca->declared_method("h", "()V")->vtable_index == -1);
  CHECK(ca->declared_method("p", "()V")->vtable_index == -1);
  CHECK(cb->find_method("f", "()V")->owner == ca);
  CHECK(cb->is_subclass_of(ca));
  CHECK_FALSE(ca->is_subclass_of(cb));
}

TEST_CASE("interfaces") {
  TestVm t;
  ClassBuilder i("Shape");
  i.access = acc::kPublic | acc::kInterface | acc::kAbstract;
  i.method(acc::kPublic | acc::kAbstract, "area", "()I", nullptr);
  t.add(i, "Shape");
  ClassBuilder sq("Square");
  sq.interfaces = {"Shape"};
  ClassBuilder::Code c;
  c.bytes = {op::iconst_4, op::ireturn};
  sq.method(acc::kPublic, "area", "()I", c);
  t.add(sq, "Square");
  ClassBuilder ab("Holder");
  ab.access |= acc::kAbstract;
  ab.interfaces = {"Shape"};
  t.add(ab, "Holder");

  Class* shape = t.vm.load_class("Shape");
  Class* square = t.vm.load_class("Square");
  CHECK(shape->is_interface());
  CHECK(square->is_assignable_to(shape));
  CHECK_FALSE(shape->is_assignable_to(square));
  CHECK(square->select_virtual("area", "()I")->owner == square);
  CHECK(shape->find_interface_method("hashCode", "()I")->owner == t.vm.object_class());
  // An abstract class finds the interface method by resolution.
  CHECK(t.vm.load_class("Holder")->find_method("area", "()I")->owner == shape);
}

TEST_CASE("array classes") {
  TestVm t;
  Class* ints = t.vm.load_class("[I");
  CHECK(ints->is_array);
  CHECK(ints->elem == 'I');
  CHECK(ints->elem_size == 4);
  CHECK(ints->super == t.vm.object_class());
  Class* strings2 = t.vm.load_class("[[Ljava/lang/String;");
  CHECK(strings2->component->name == "[Ljava/lang/String;");
  CHECK(strings2->component->component == t.vm.string_class());
  Class* objects = t.vm.load_class("[Ljava/lang/Object;");
  CHECK(strings2->is_assignable_to(objects));
  CHECK(strings2->component->is_assignable_to(objects));
  CHECK(ints->is_assignable_to(t.vm.object_class()));
  CHECK_FALSE(ints->is_assignable_to(objects));
  CHECK_FALSE(ints->is_assignable_to(t.vm.load_class("[J")));
  CHECK(ints->is_assignable_to(t.vm.load_class("java/lang/Cloneable")));
  CHECK(t.vm.load_class("[Z")->elem_size == 1);
  CHECK(t.vm.load_class("[J")->elem_size == 8);
  CHECK(objects->java_name() == "[Ljava.lang.Object;");
}

TEST_CASE("linkage errors") {
  TestVm t;
  CHECK(java_error(t, "Missing") == "java/lang/NoClassDefFoundError: Missing");
  CHECK(java_error(t, "java/util/ArrayList").find("minilib does not provide") != std::string::npos);

  ClassBuilder x("X", "Y");
  ClassBuilder y("Y", "X");
  t.add(x, "X");
  t.add(y, "Y");
  CHECK(java_error(t, "X").starts_with("java/lang/ClassCircularityError"));

  ClassBuilder sub("SubOfString", "java/lang/String");
  t.add(sub, "SubOfString");
  CHECK(java_error(t, "SubOfString") == "java/lang/VerifyError: Cannot inherit from final class java.lang.String");

  ClassBuilder sub2("SubOfIface", "java/lang/Comparable");
  t.add(sub2, "SubOfIface");
  CHECK(java_error(t, "SubOfIface").starts_with("java/lang/IncompatibleClassChangeError"));

  ClassBuilder named("Right");
  t.source->add("Wrong", named.build());
  CHECK(java_error(t, "Wrong") == "java/lang/NoClassDefFoundError: Wrong (wrong name: Right)");

  t.source->add("Junk", {0xca, 0xfe});
  CHECK(java_error(t, "Junk").starts_with("java/lang/ClassFormatError: Junk.class (in memory): truncated"));
}

TEST_CASE("strings") {
  TestVm t;
  Object* s = t.vm.new_string(u"héllo €");
  CHECK(s->klass == t.vm.string_class());
  CHECK(t.vm.string_chars(s) == u"héllo €");
  CHECK(t.vm.string_utf8(s) == "h\xc3\xa9llo \xe2\x82\xac");
  CHECK(t.vm.intern(u"abc") == t.vm.intern(u"abc"));
  CHECK(t.vm.intern(u"abc") != t.vm.new_string(u"abc"));
  CHECK(utf16_to_utf8(u"\U0001F600") == "\xf0\x9f\x98\x80");
  CHECK(utf16_to_utf8(std::u16string(1, char16_t(0xd800))) == "?");
  CHECK(utf8_to_utf16("\xf0\x9f\x98\x80") == u"\U0001F600");
}

TEST_CASE("allocation errors") {
  TestVm t(1 << 20);  // 1 MiB
  Class* ints = t.vm.load_class("[I");
  ArrayObject* a = t.vm.new_array(ints, 10);
  CHECK(a->length == 10);
  CHECK(array_data<int32_t>(a)[9] == 0);
  CHECK_THROWS_WITH_AS(t.vm.new_array(ints, -1), "java/lang/NegativeArraySizeException: -1", JavaException);
  std::string message;
  try {
    for (int i = 0; i < 1000; ++i) t.vm.new_array(ints, 10000);
  } catch (const JavaException& e) {
    CHECK(e.class_name() == "java/lang/OutOfMemoryError");
    message = e.message();
  }
  CHECK(message.starts_with("Java heap space"));
  CHECK(message.find("heap limit 1048576 bytes") != std::string::npos);

  Object* o = t.vm.new_object(t.vm.object_class());
  uint32_t h = t.vm.identity_hash(o);
  CHECK(h != 0);
  CHECK(t.vm.identity_hash(o) == h);
}
