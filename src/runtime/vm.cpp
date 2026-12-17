#include "runtime/vm.h"

#include <unistd.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <utility>

#include "util/error.h"

namespace minijvm {

std::string JavaException::java_string() const {
  std::string s = class_name_;
  std::replace(s.begin(), s.end(), '/', '.');
  if (!message_.empty()) s += ": " + message_;
  return s;
}

// ------------------------------------------------------------ class sources

std::optional<std::vector<uint8_t>> DirectorySource::find(const std::string& name, std::string& origin) {
  std::filesystem::path p = std::filesystem::path(dir_) / (name + ".class");
  std::ifstream in(p, std::ios::binary);
  if (!in) return std::nullopt;
  origin = p.string();
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

std::optional<std::vector<uint8_t>> MemorySource::find(const std::string& name, std::string& origin) {
  auto it = classes_.find(name);
  if (it == classes_.end()) return std::nullopt;
  origin = name + ".class (in memory)";
  return it->second;
}

// ------------------------------------------------------------ setup

Vm::Vm(const VmOptions& options) : options_(options), heap_(options.heap_limit) {
  if (!std::filesystem::is_regular_file(std::filesystem::path(options_.minilib_dir) / "java/lang/Object.class")) {
    throw VmError("minilib not found: " + options_.minilib_dir +
                  "/java/lang/Object.class is missing (set --minilib or MINIJVM_MINILIB)");
  }
  minilib_ = std::make_unique<DirectorySource>(options_.minilib_dir);
  for (const std::string& dir : options_.classpath) app_sources_.push_back(std::make_unique<DirectorySource>(dir));

  object_class_ = load_class("java/lang/Object");
  string_class_ = load_class("java/lang/String");
  char_array_class_ = load_class("[C");
  Field* value = string_class_->declared_field("value", "[C");
  if (!value || value->is_static()) throw VmError("minilib java/lang/String has no char[] value field");
  string_value_offset_ = value->offset;
}

Vm::~Vm() { flush(); }

// ------------------------------------------------------------ loading

std::optional<std::vector<uint8_t>> Vm::find_bytes(const std::string& name, std::string& origin) {
  if (auto bytes = minilib_->find(name, origin)) return bytes;
  // Platform classes come only from minilib, never from the classpath.
  if (name.starts_with("java/")) return std::nullopt;
  for (auto& src : app_sources_) {
    if (auto bytes = src->find(name, origin)) return bytes;
  }
  return std::nullopt;
}

Class* Vm::find_loaded(std::string_view name) const {
  auto it = classes_.find(std::string(name));
  return it == classes_.end() ? nullptr : it->second.get();
}

Class* Vm::load_class(std::string_view name_view) {
  if (Class* c = find_loaded(name_view)) return c;
  std::string name(name_view);
  if (!name.empty() && name[0] == '[') return define_array_class(name);
  return define_class(name);
}

Class* Vm::array_class_of(std::string_view elem_descriptor) {
  return load_class("[" + std::string(elem_descriptor));
}

namespace {

uint32_t size_of_type(char t) {
  switch (t) {
    case 'J': case 'D': case 'L': case '[': return 8;
    case 'I': case 'F': return 4;
    case 'S': case 'C': return 2;
    default: return 1;  // 'B', 'Z'
  }
}

}  // namespace

Class* Vm::define_class(const std::string& name) {
  std::string origin;
  auto bytes = find_bytes(name, origin);
  if (!bytes) {
    std::string msg = name;
    if (name.starts_with("java/")) msg += " (minijvm's minilib does not provide this class)";
    throw JavaException("java/lang/NoClassDefFoundError", msg);
  }
  if (loading_.count(name)) throw JavaException("java/lang/ClassCircularityError", name);

  std::unique_ptr<ClassFile> cf;
  try {
    cf = std::make_unique<ClassFile>(parse_class_file(*bytes, origin));
  } catch (const ClassFormatError& e) {
    std::string msg = e.what();
    msg.erase(0, std::string("ClassFormatError: ").size());
    throw JavaException("java/lang/ClassFormatError", msg);
  }
  if (cf->this_class != name) {
    throw JavaException("java/lang/NoClassDefFoundError", name + " (wrong name: " + cf->this_class + ")");
  }

  loading_.insert(name);
  struct Unmark {
    std::unordered_set<std::string>& set;
    const std::string& n;
    ~Unmark() { set.erase(n); }
  } unmark{loading_, name};

  auto c = std::make_unique<Class>();
  c->name = name;
  c->access = cf->access;
  if (!cf->super_class.empty()) {
    c->super = load_class(cf->super_class);
    if (c->super->is_interface()) {
      throw JavaException("java/lang/IncompatibleClassChangeError",
                          "class " + c->java_name() + " has interface " + c->super->java_name() + " as super class");
    }
    if (c->super->access & acc::kFinal) {
      throw JavaException("java/lang/VerifyError",
                          "Cannot inherit from final class " + c->super->java_name());
    }
  }
  for (const std::string& iname : cf->interfaces) {
    Class* i = load_class(iname);
    if (!i->is_interface()) {
      throw JavaException("java/lang/IncompatibleClassChangeError",
                          "class " + c->java_name() + " can not implement " + i->java_name() + ", because it is not an interface");
    }
    c->interfaces.push_back(i);
  }
  c->file = std::move(cf);
  link(c.get());
  Class* raw = c.get();
  classes_[name] = std::move(c);
  return raw;
}

void Vm::link(Class* c) {
  const ClassFile& cf = *c->file;
  c->cp_cache.assign(cf.cp.size(), nullptr);

  // Fields: statics get a slot each; instance fields are packed after the
  // superclass's fields, largest first, each aligned to its size.
  c->instance_size = c->super ? c->super->instance_size : static_cast<uint32_t>(kObjectHeaderSize);
  c->fields.reserve(cf.fields.size());
  for (const FieldInfo& fi : cf.fields) {
    Field f;
    f.owner = c;
    f.name = fi.name;
    f.descriptor = fi.descriptor;
    f.access = fi.access;
    f.constant_value = fi.constant_value;
    c->fields.push_back(std::move(f));
  }
  std::vector<Field*> instance;
  uint32_t static_count = 0;
  for (Field& f : c->fields) {
    if (f.is_static()) {
      f.offset = static_count++;
    } else {
      instance.push_back(&f);
    }
  }
  c->statics.assign(static_count, slot_j(0));
  std::stable_sort(instance.begin(), instance.end(),
                   [](Field* a, Field* b) { return size_of_type(a->type()) > size_of_type(b->type()); });
  uint32_t offset = c->instance_size;
  for (Field* f : instance) {
    uint32_t size = size_of_type(f->type());
    offset = (offset + size - 1) & ~(size - 1);
    f->offset = offset;
    offset += size;
  }
  c->instance_size = (offset + 7) & ~7u;

  // Methods.
  c->methods.reserve(cf.methods.size());
  for (const MethodInfo& mi : cf.methods) {
    Method m;
    m.owner = c;
    m.name = mi.name;
    m.descriptor = mi.descriptor;
    m.access = mi.access;
    m.sig = *parse_method_descriptor(mi.descriptor);  // validated by the parser
    m.arg_slots = m.sig.arg_slots + (m.is_static() ? 0 : 1);
    m.code = mi.code ? &*mi.code : nullptr;
    c->methods.push_back(std::move(m));
  }

  // Virtual dispatch table: inherit, then override or append.
  if (c->is_interface()) return;
  if (c->super) c->vtable = c->super->vtable;
  for (Method& m : c->methods) {
    if (m.is_static() || m.is_private() || m.name[0] == '<') continue;
    auto it = std::find_if(c->vtable.begin(), c->vtable.end(), [&](Method* v) {
      return v->name == m.name && v->descriptor == m.descriptor;
    });
    if (it != c->vtable.end()) {
      if ((*it)->access & acc::kFinal) {
        throw JavaException("java/lang/IncompatibleClassChangeError",
                            "class " + c->java_name() + " overrides final method " + (*it)->name + (*it)->descriptor);
      }
      m.vtable_index = static_cast<int>(it - c->vtable.begin());
      *it = &m;
    } else {
      m.vtable_index = static_cast<int>(c->vtable.size());
      c->vtable.push_back(&m);
    }
  }
}

Class* Vm::define_array_class(const std::string& name) {
  if (!is_valid_field_descriptor(name)) throw JavaException("java/lang/NoClassDefFoundError", name);
  auto c = std::make_unique<Class>();
  c->name = name;
  c->is_array = true;
  c->elem = name[1];
  c->elem_size = size_of_type(c->elem);
  if (c->elem == 'L') {
    c->component = load_class(name.substr(2, name.size() - 3));
  } else if (c->elem == '[') {
    c->component = load_class(name.substr(1));
  }
  c->access = acc::kPublic | acc::kFinal | acc::kAbstract;
  if (c->component) c->access = (c->component->access & (acc::kPublic)) | acc::kFinal | acc::kAbstract;
  c->super = object_class_;
  c->vtable = object_class_->vtable;
  c->instance_size = kArrayDataOffset;
  c->state = InitState::Initialized;  // array classes need no initialisation
  Class* raw = c.get();
  classes_[name] = std::move(c);
  return raw;
}

// ------------------------------------------------------------ objects

namespace {

[[noreturn]] void out_of_memory(const Heap& heap, size_t requested) {
  throw JavaException("java/lang/OutOfMemoryError",
                      "Java heap space (minijvm heap limit " + std::to_string(heap.limit()) + " bytes, " +
                          std::to_string(heap.used()) + " used, request of " + std::to_string(requested) +
                          " bytes; there is no garbage collector in this version, use -Xmx to raise the limit)");
}

}  // namespace

Object* Vm::new_object(Class* klass) {
  Object* o = heap_.allocate(klass->instance_size, klass);
  if (!o) out_of_memory(heap_, klass->instance_size);
  return o;
}

ArrayObject* Vm::new_array(Class* array_class, int32_t length) {
  if (length < 0) throw JavaException("java/lang/NegativeArraySizeException", std::to_string(length));
  size_t bytes = kArrayDataOffset + static_cast<size_t>(length) * array_class->elem_size;
  Object* o = heap_.allocate(bytes, array_class);
  if (!o) out_of_memory(heap_, bytes);
  auto* a = static_cast<ArrayObject*>(o);
  a->length = length;
  return a;
}

uint32_t Vm::identity_hash(Object* o) {
  if (o->hash == 0) {
    // xorshift32; identity hashes are positive and never 0, like HotSpot's.
    do {
      hash_state_ ^= hash_state_ << 13;
      hash_state_ ^= hash_state_ >> 17;
      hash_state_ ^= hash_state_ << 5;
    } while ((hash_state_ & 0x7fffffff) == 0);
    o->hash = hash_state_ & 0x7fffffff;
  }
  return o->hash;
}

// ------------------------------------------------------------ strings

Object* Vm::new_string(std::u16string_view chars) {
  ArrayObject* value = new_array(char_array_class_, static_cast<int32_t>(chars.size()));
  std::copy(chars.begin(), chars.end(), array_data<char16_t>(value));
  Object* s = new_object(string_class_);
  store<Object*>(s, string_value_offset_, value);
  return s;
}

Object* Vm::new_string_utf8(std::string_view utf8) { return new_string(utf8_to_utf16(utf8)); }

Object* Vm::intern(std::u16string_view chars) {
  std::u16string key(chars);
  auto it = interned_.find(key);
  if (it != interned_.end()) return it->second;
  Object* s = new_string(chars);
  interned_.emplace(std::move(key), s);
  return s;
}

std::u16string Vm::string_chars(Object* str) {
  auto* value = load<ArrayObject*>(str, string_value_offset_);
  if (!value) return {};
  const char16_t* data = array_data<char16_t>(value);
  return std::u16string(data, data + value->length);
}

std::string Vm::string_utf8(Object* str) { return utf16_to_utf8(string_chars(str)); }

std::string utf16_to_utf8(std::u16string_view s) {
  std::string out;
  out.reserve(s.size());
  for (size_t i = 0; i < s.size(); ++i) {
    uint32_t c = s[i];
    if (c >= 0xd800 && c <= 0xdbff && i + 1 < s.size() && s[i + 1] >= 0xdc00 && s[i + 1] <= 0xdfff) {
      c = 0x10000 + ((c - 0xd800) << 10) + (s[i + 1] - 0xdc00);
      ++i;
    } else if (c >= 0xd800 && c <= 0xdfff) {
      c = '?';
    }
    if (c < 0x80) {
      out.push_back(static_cast<char>(c));
    } else if (c < 0x800) {
      out.push_back(static_cast<char>(0xc0 | (c >> 6)));
      out.push_back(static_cast<char>(0x80 | (c & 0x3f)));
    } else if (c < 0x10000) {
      out.push_back(static_cast<char>(0xe0 | (c >> 12)));
      out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3f)));
      out.push_back(static_cast<char>(0x80 | (c & 0x3f)));
    } else {
      out.push_back(static_cast<char>(0xf0 | (c >> 18)));
      out.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3f)));
      out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3f)));
      out.push_back(static_cast<char>(0x80 | (c & 0x3f)));
    }
  }
  return out;
}

std::u16string utf8_to_utf16(std::string_view s) {
  std::u16string out;
  out.reserve(s.size());
  size_t i = 0;
  while (i < s.size()) {
    auto b = static_cast<uint8_t>(s[i]);
    uint32_t c = 0;
    size_t n = 1;
    if (b < 0x80) { c = b; n = 1; }
    else if ((b & 0xe0) == 0xc0) { c = b & 0x1f; n = 2; }
    else if ((b & 0xf0) == 0xe0) { c = b & 0x0f; n = 3; }
    else if ((b & 0xf8) == 0xf0) { c = b & 0x07; n = 4; }
    else { out.push_back(u'�'); ++i; continue; }
    if (i + n > s.size()) { out.push_back(u'�'); break; }
    for (size_t k = 1; k < n; ++k) c = (c << 6) | (static_cast<uint8_t>(s[i + k]) & 0x3f);
    if (c >= 0x10000) {
      c -= 0x10000;
      out.push_back(static_cast<char16_t>(0xd800 + (c >> 10)));
      out.push_back(static_cast<char16_t>(0xdc00 + (c & 0x3ff)));
    } else {
      out.push_back(static_cast<char16_t>(c));
    }
    i += n;
  }
  return out;
}

// ------------------------------------------------------------ natives

NativeFn Vm::native_for(Method& m) {
  if (m.native) return m.native;
  auto it = natives_.find(m.full_name());
  if (it == natives_.end()) {
    throw JavaException("java/lang/UnsatisfiedLinkError",
                        "'" + m.full_name() + "' (no native implementation in minijvm)");
  }
  m.native = it->second;
  return m.native;
}

// ------------------------------------------------------------ output

namespace {

void write_all(int fd, std::string_view bytes) {
  while (!bytes.empty()) {
    ssize_t n = ::write(fd, bytes.data(), bytes.size());
    if (n <= 0) return;  // nowhere to report a failing stdout
    bytes.remove_prefix(static_cast<size_t>(n));
  }
}

}  // namespace

void Vm::write(int fd, std::string_view bytes) {
  if (fd == 1) {
    out_buffer_.append(bytes);
    if (out_buffer_.size() >= (size_t{1} << 16)) flush();
  } else {
    flush();
    write_all(2, bytes);
  }
}

void Vm::flush() {
  write_all(1, out_buffer_);
  out_buffer_.clear();
}

}  // namespace minijvm
