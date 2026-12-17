// Native methods declared by minilib.
#include <chrono>
#include <cstring>
#include <utility>

#include "interp/interpreter.h"

namespace minijvm {
namespace {

[[noreturn]] void raise(const char* class_name, std::string message) {
  throw JavaException(class_name, std::move(message));
}

std::string type_name(Class* c) {
  if (!c->is_array) return c->java_name();
  static const char* kPrim[][2] = {{"Z", "boolean"}, {"B", "byte"}, {"C", "char"}, {"S", "short"},
                                   {"I", "int"},     {"J", "long"}, {"F", "float"}, {"D", "double"}};
  std::string elem = c->name.substr(1);
  if (c->elem == 'L' || c->elem == '[') return type_name(c->component) + "[]";
  for (auto& p : kPrim) {
    if (elem == p[0]) return std::string(p[1]) + "[]";
  }
  return c->java_name();
}

// java.lang.Object

void object_hash_code(Thread& t, Slot* args, Slot* result) { result->i = static_cast<int32_t>(t.vm.identity_hash(args[0].ref)); }

void object_clone(Thread& t, Slot* args, Slot* result) {
  Object* src = args[0].ref;
  Class* c = src->klass;
  if (c->is_array) {
    auto* a = static_cast<ArrayObject*>(src);
    ArrayObject* copy = t.vm.new_array(c, a->length);
    std::memcpy(array_data<std::byte>(copy), array_data<std::byte>(a), static_cast<size_t>(a->length) * c->elem_size);
    result->ref = copy;
    return;
  }
  Class* cloneable = t.vm.find_loaded("java/lang/Cloneable");
  if (!cloneable || !c->implements(cloneable)) raise("java/lang/CloneNotSupportedException", c->java_name());
  Object* copy = t.vm.new_object(c);
  std::memcpy(raw_bytes(copy) + kObjectHeaderSize, raw_bytes(src) + kObjectHeaderSize, c->instance_size - kObjectHeaderSize);
  result->ref = copy;
}

void object_class_name(Thread& t, Slot* args, Slot* result) {
  result->ref = t.vm.new_string_utf8(args[0].ref->klass->java_name());
}

// java.lang.String

void string_intern(Thread& t, Slot* args, Slot* result) { result->ref = t.vm.intern(t.vm.string_chars(args[0].ref)); }

// java.lang.System

void system_arraycopy(Thread&, Slot* args, Slot*) {
  Object* src_obj = args[0].ref;
  int32_t src_pos = args[1].i;
  Object* dst_obj = args[2].ref;
  int32_t dst_pos = args[3].i;
  int32_t length = args[4].i;
  if (!src_obj || !dst_obj) raise("java/lang/NullPointerException", "");
  Class* sc = src_obj->klass;
  Class* dc = dst_obj->klass;
  if (!sc->is_array) raise("java/lang/ArrayStoreException", "arraycopy: source type " + sc->java_name() + " is not an array");
  if (!dc->is_array) raise("java/lang/ArrayStoreException", "arraycopy: destination type " + dc->java_name() + " is not an array");
  bool src_ref = sc->elem == 'L' || sc->elem == '[';
  bool dst_ref = dc->elem == 'L' || dc->elem == '[';
  if (src_ref != dst_ref || (!src_ref && sc != dc)) {
    raise("java/lang/ArrayStoreException",
          "arraycopy: type mismatch: can not copy " + type_name(sc) + " into " + type_name(dc));
  }
  auto* src = static_cast<ArrayObject*>(src_obj);
  auto* dst = static_cast<ArrayObject*>(dst_obj);
  auto oob = [&](const std::string& what, int64_t index, ArrayObject* a) {
    raise("java/lang/ArrayIndexOutOfBoundsException",
          "arraycopy: " + what + " " + std::to_string(index) + " out of bounds for " +
              (a->klass->elem == 'L' || a->klass->elem == '[' ? "object array" : type_name(a->klass).substr(0, type_name(a->klass).size() - 2)) +
              "[" + std::to_string(a->length) + "]");
  };
  if (src_pos < 0) oob("source index", src_pos, src);
  if (dst_pos < 0) oob("destination index", dst_pos, dst);
  if (length < 0) raise("java/lang/ArrayIndexOutOfBoundsException", "arraycopy: length " + std::to_string(length) + " is negative");
  if (int64_t{src_pos} + length > src->length) oob("last source index", int64_t{src_pos} + length, src);
  if (int64_t{dst_pos} + length > dst->length) oob("last destination index", int64_t{dst_pos} + length, dst);
  if (length == 0) return;
  size_t es = sc->elem_size;
  if (!src_ref || sc->component->is_assignable_to(dc->component)) {
    std::memmove(array_data<std::byte>(dst) + static_cast<size_t>(dst_pos) * es,
                 array_data<std::byte>(src) + static_cast<size_t>(src_pos) * es, static_cast<size_t>(length) * es);
    return;
  }
  // Element-by-element with store checks; elements before a failure stay copied.
  Object** s = array_data<Object*>(src) + src_pos;
  Object** d = array_data<Object*>(dst) + dst_pos;
  for (int32_t i = 0; i < length; ++i) {
    Object* o = s[i];
    if (o && !o->klass->is_assignable_to(dc->component)) {
      raise("java/lang/ArrayStoreException", "arraycopy: element type mismatch: can not cast one of the elements of " +
                                                 type_name(sc) + " to the type of the destination array, " +
                                                 type_name(dc->component));
    }
    d[i] = o;
  }
}

void system_current_time_millis(Thread&, Slot*, Slot* result) {
  using namespace std::chrono;
  result->j = duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

void system_nano_time(Thread&, Slot*, Slot* result) {
  using namespace std::chrono;
  result->j = duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count();
}

void system_exit(Thread& t, Slot* args, Slot*) {
  t.vm.exit_status = args[0].i;
  throw ExitRequest{args[0].i};
}

void system_identity_hash_code(Thread& t, Slot* args, Slot* result) {
  result->i = args[0].ref ? static_cast<int32_t>(t.vm.identity_hash(args[0].ref)) : 0;
}

void system_raise(Thread& t, Slot* args, Slot*) {
  std::string name = args[0].ref ? t.vm.string_utf8(args[0].ref) : "java/lang/RuntimeException";
  std::string message = args[1].ref ? t.vm.string_utf8(args[1].ref) : "";
  throw JavaException(name, message);
}

// java.io.PrintStream

void print_stream_write(Thread& t, Slot* args, Slot*) {
  int fd = args[0].i;
  t.vm.write(fd == 2 ? 2 : 1, t.vm.string_utf8(args[1].ref));
}

void print_stream_flush(Thread& t, Slot*, Slot*) { t.vm.flush(); }

}  // namespace

void register_builtin_natives(Vm& vm) {
  vm.register_native("java/lang/Object.hashCode()I", object_hash_code);
  vm.register_native("java/lang/Object.clone()Ljava/lang/Object;", object_clone);
  vm.register_native("java/lang/Object.className(Ljava/lang/Object;)Ljava/lang/String;", object_class_name);
  vm.register_native("java/lang/String.intern()Ljava/lang/String;", string_intern);
  vm.register_native("java/lang/System.arraycopy(Ljava/lang/Object;ILjava/lang/Object;II)V", system_arraycopy);
  vm.register_native("java/lang/System.currentTimeMillis()J", system_current_time_millis);
  vm.register_native("java/lang/System.nanoTime()J", system_nano_time);
  vm.register_native("java/lang/System.exit(I)V", system_exit);
  vm.register_native("java/lang/System.identityHashCode(Ljava/lang/Object;)I", system_identity_hash_code);
  vm.register_native("java/lang/System.raise(Ljava/lang/String;Ljava/lang/String;)V", system_raise);
  vm.register_native("java/io/PrintStream.write(ILjava/lang/String;)V", print_stream_write);
  vm.register_native("java/io/PrintStream.flush()V", print_stream_flush);
}

}  // namespace minijvm
