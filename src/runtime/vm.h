// The VM context: class loading and linking, allocation, strings, natives
// and output. One Vm runs one program.
#pragma once

#include <cstdint>
#include <exception>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "heap/heap.h"
#include "runtime/class.h"

namespace minijvm {

// A Java exception raised by the VM or by minilib (System.raise), named by
// its internal class name, e.g. "java/lang/ArithmeticException". v1 has no
// exception objects or handlers: the interpreter reports these as uncaught.
class JavaException : public std::exception {
 public:
  JavaException(std::string class_name, std::string message)
      : class_name_(std::move(class_name)), message_(std::move(message)) {
    what_ = class_name_ + ": " + message_;
  }
  const std::string& class_name() const { return class_name_; }
  const std::string& message() const { return message_; }
  const char* what() const noexcept override { return what_.c_str(); }

  // "Main.f(Main.java:12)" per frame, innermost first; filled by the
  // interpreter when the exception first unwinds through Java frames.
  std::vector<std::string> stack_trace;
  bool trace_captured = false;
  // For ExceptionInInitializerError: the exception <clinit> threw.
  std::shared_ptr<JavaException> cause;

  // "java.lang.ArithmeticException: / by zero", as Throwable.toString prints.
  std::string java_string() const;

 private:
  std::string class_name_;
  std::string message_;
  std::string what_;
};

// Where class files come from.
class ClassSource {
 public:
  virtual ~ClassSource() = default;
  // Returns the bytes of the class with this internal name, and sets origin
  // to a description for error messages, or returns nullopt.
  virtual std::optional<std::vector<uint8_t>> find(const std::string& name, std::string& origin) = 0;
};

// Reads <dir>/<name>.class.
class DirectorySource : public ClassSource {
 public:
  explicit DirectorySource(std::string dir) : dir_(std::move(dir)) {}
  std::optional<std::vector<uint8_t>> find(const std::string& name, std::string& origin) override;

 private:
  std::string dir_;
};

// Class bytes held in memory (used by tests).
class MemorySource : public ClassSource {
 public:
  void add(const std::string& name, std::vector<uint8_t> bytes) { classes_[name] = std::move(bytes); }
  std::optional<std::vector<uint8_t>> find(const std::string& name, std::string& origin) override;

 private:
  std::map<std::string, std::vector<uint8_t>> classes_;
};

struct VmOptions {
  std::string minilib_dir = MINIJVM_DEFAULT_MINILIB;
  std::vector<std::string> classpath;
  size_t heap_limit = Heap::kDefaultLimit;
  size_t stack_slots = size_t{1} << 20;  // operand stack + locals, per thread
};

class Vm {
 public:
  explicit Vm(const VmOptions& options);
  ~Vm();

  const VmOptions& options() const { return options_; }
  Heap& heap() { return heap_; }

  // Adds a source searched after minilib and the classpath (tests use this).
  void add_source(std::unique_ptr<ClassSource> source) { app_sources_.push_back(std::move(source)); }

  // ------------------------------------------------------------ classes
  // Loads and links a class (or creates an array class) without initialising
  // it. Throws JavaException (NoClassDefFoundError, ClassFormatError,
  // IncompatibleClassChangeError, ClassCircularityError) on failure.
  Class* load_class(std::string_view name);
  Class* find_loaded(std::string_view name) const;
  Class* object_class() { return object_class_; }
  Class* string_class() { return string_class_; }
  // The array class whose elements have the given descriptor, e.g. "I".
  Class* array_class_of(std::string_view elem_descriptor);
  size_t loaded_class_count() const { return classes_.size(); }

  // ------------------------------------------------------------ objects
  // Allocate zeroed objects. Throw JavaException(OutOfMemoryError) when the
  // heap limit is reached and NegativeArraySizeException for length < 0.
  Object* new_object(Class* klass);
  ArrayObject* new_array(Class* array_class, int32_t length);
  uint32_t identity_hash(Object* o);

  // ------------------------------------------------------------ strings
  Object* new_string(std::u16string_view chars);
  Object* new_string_utf8(std::string_view utf8);  // from standard UTF-8 (ASCII in practice)
  // The canonical String for these characters (literals, String.intern).
  Object* intern(std::u16string_view chars);
  std::u16string string_chars(Object* str);
  std::string string_utf8(Object* str);  // UTF-8; unpaired surrogates become '?'

  // ------------------------------------------------------------ natives
  void register_native(const std::string& key, NativeFn fn) { natives_[key] = fn; }
  // Binds and returns the native implementation, or throws
  // UnsatisfiedLinkError.
  NativeFn native_for(Method& m);

  // ------------------------------------------------------------ output
  // Buffered writes to file descriptors 1 and 2. stderr writes flush stdout
  // first so interleaving matches the program's order.
  void write(int fd, std::string_view bytes);
  void flush();

  // Exit status requested by System.exit, if any.
  std::optional<int> exit_status;

 private:
  Class* define_class(const std::string& name);
  Class* define_array_class(const std::string& name);
  void link(Class* c);
  std::optional<std::vector<uint8_t>> find_bytes(const std::string& name, std::string& origin);

  VmOptions options_;
  Heap heap_;
  std::unique_ptr<ClassSource> minilib_;
  std::vector<std::unique_ptr<ClassSource>> app_sources_;
  std::unordered_map<std::string, std::unique_ptr<Class>> classes_;
  std::unordered_set<std::string> loading_;  // for circularity detection
  Class* object_class_ = nullptr;
  Class* string_class_ = nullptr;
  Class* char_array_class_ = nullptr;
  uint32_t string_value_offset_ = 0;
  std::unordered_map<std::u16string, Object*> interned_;
  std::unordered_map<std::string, NativeFn> natives_;
  uint32_t hash_state_ = 0x2545f491;
  std::string out_buffer_;
};

// UTF-16 to UTF-8 (unpaired surrogates become '?', as Java's encoder does).
std::string utf16_to_utf8(std::u16string_view s);
std::u16string utf8_to_utf16(std::string_view s);

}  // namespace minijvm
