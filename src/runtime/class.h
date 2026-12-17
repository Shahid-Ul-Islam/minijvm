// Runtime representation of loaded classes, their fields and methods.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "classfile/classfile.h"
#include "classfile/descriptor.h"
#include "heap/heap.h"

namespace minijvm {

class Class;
class Thread;

// One operand-stack or local-variable slot. long values use the first of two
// slots, as in the JVM specification, so slot indices match the bytecode.
union Slot {
  int32_t i;
  int64_t j;
  Object* ref;
  uint64_t raw;
};
static_assert(sizeof(Slot) == 8);

inline Slot slot_i(int32_t v) { Slot s; s.raw = 0; s.i = v; return s; }
inline Slot slot_j(int64_t v) { Slot s; s.j = v; return s; }
inline Slot slot_ref(Object* v) { Slot s; s.raw = 0; s.ref = v; return s; }

// A native method receives its arguments (receiver first for instance
// methods) and writes its result, if any, to *result.
using NativeFn = void (*)(Thread& thread, Slot* args, Slot* result);

struct Field {
  Class* owner = nullptr;
  std::string name;
  std::string descriptor;
  uint16_t access = 0;
  uint16_t constant_value = 0;  // ConstantValue cp index for static finals
  // Instance fields: byte offset in the object. Static fields: index into
  // owner->statics.
  uint32_t offset = 0;

  bool is_static() const { return access & acc::kStatic; }
  char type() const { return descriptor[0]; }
};

struct Method {
  Class* owner = nullptr;
  std::string name;
  std::string descriptor;
  uint16_t access = 0;
  MethodDescriptor sig;
  int arg_slots = 0;  // including the receiver for instance methods
  const CodeAttribute* code = nullptr;  // null for native and abstract methods
  int vtable_index = -1;               // -1 for static, private and <init>
  NativeFn native = nullptr;           // bound on first call

  bool is_static() const { return access & acc::kStatic; }
  bool is_native() const { return access & acc::kNative; }
  bool is_abstract() const { return access & acc::kAbstract; }
  bool is_private() const { return access & acc::kPrivate; }
  char return_type() const { return sig.ret[0]; }

  // "pkg/Cls.name(desc)" for diagnostics.
  std::string full_name() const;
  // Source line for a bytecode offset, or -1 if unknown.
  int line_for(uint32_t pc) const;
};

enum class InitState : uint8_t {
  Linked,        // loaded and laid out; static initialiser not run yet
  Initializing,  // <clinit> running
  Initialized,
  Erroneous,     // <clinit> failed
};

class Class {
 public:
  std::string name;  // internal form: "java/lang/String", "[I"
  uint16_t access = 0;
  Class* super = nullptr;
  std::vector<Class*> interfaces;  // direct superinterfaces

  std::vector<Field> fields;     // declared fields
  std::vector<Method> methods;   // declared methods
  std::vector<Method*> vtable;   // virtual dispatch table, inherited first
  uint32_t instance_size = kObjectHeaderSize;  // bytes, including header
  std::vector<Slot> statics;     // storage for static fields
  InitState state = InitState::Linked;

  // Arrays: elem is the component descriptor's first char ('I', 'L', '[' ...),
  // component is the component class for reference arrays.
  bool is_array = false;
  char elem = 0;
  Class* component = nullptr;
  uint32_t elem_size = 0;

  std::unique_ptr<ClassFile> file;  // null for array classes
  // Per-constant-pool-index cache of resolved Class*, Field*, Method* or
  // interned String objects, filled lazily by the interpreter.
  std::vector<void*> cp_cache;

  bool is_interface() const { return access & acc::kInterface; }
  bool is_abstract() const { return access & acc::kAbstract; }
  const ConstantPool& cp() const { return file->cp; }
  const std::string& source_file() const;

  // Declared member lookup (this class only).
  Field* declared_field(std::string_view n, std::string_view d);
  Method* declared_method(std::string_view n, std::string_view d);

  // Field resolution (JVMS 5.4.3.2): this class, superinterfaces, superclass.
  Field* find_field(std::string_view n, std::string_view d);
  // Method resolution (JVMS 5.4.3.3): this class and superclasses, then
  // superinterfaces.
  Method* find_method(std::string_view n, std::string_view d);
  // Interface method resolution (JVMS 5.4.3.4).
  Method* find_interface_method(std::string_view n, std::string_view d);
  // Selection for invokevirtual/invokeinterface: the first non-abstract
  // instance method with this name and descriptor in the class chain.
  Method* select_virtual(std::string_view n, std::string_view d);

  // True if an instance of this class can be assigned to a variable of type
  // `target` (JVMS checkcast/instanceof rules).
  bool is_assignable_to(const Class* target) const;
  bool is_subclass_of(const Class* other) const;
  bool implements(const Class* iface) const;

  // "java.lang.String", "[I", "[Ljava.lang.String;" (Class.getName format).
  std::string java_name() const;
};

}  // namespace minijvm
