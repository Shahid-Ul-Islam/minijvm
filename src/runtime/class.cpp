#include "runtime/class.h"

#include <algorithm>

namespace minijvm {

std::string Method::full_name() const { return owner->name + "." + name + descriptor; }

int Method::line_for(uint32_t pc) const {
  if (!code) return -1;
  int line = -1;
  uint32_t best = 0;
  for (const auto& ln : code->line_numbers) {
    if (ln.start_pc <= pc && (line < 0 || ln.start_pc >= best)) {
      best = ln.start_pc;
      line = ln.line;
    }
  }
  return line;
}

const std::string& Class::source_file() const {
  static const std::string kEmpty;
  return file ? file->source_file : kEmpty;
}

Field* Class::declared_field(std::string_view n, std::string_view d) {
  for (Field& f : fields) {
    if (f.name == n && f.descriptor == d) return &f;
  }
  return nullptr;
}

Method* Class::declared_method(std::string_view n, std::string_view d) {
  for (Method& m : methods) {
    if (m.name == n && m.descriptor == d) return &m;
  }
  return nullptr;
}

Field* Class::find_field(std::string_view n, std::string_view d) {
  if (Field* f = declared_field(n, d)) return f;
  for (Class* i : interfaces) {
    if (Field* f = i->find_field(n, d)) return f;
  }
  return super ? super->find_field(n, d) : nullptr;
}

namespace {

Method* find_in_superinterfaces(Class* c, std::string_view n, std::string_view d) {
  for (Class* i : c->interfaces) {
    if (Method* m = i->declared_method(n, d); m && !m->is_static() && !m->is_private()) return m;
    if (Method* m = find_in_superinterfaces(i, n, d)) return m;
  }
  return c->super ? find_in_superinterfaces(c->super, n, d) : nullptr;
}

}  // namespace

Method* Class::find_method(std::string_view n, std::string_view d) {
  for (Class* c = this; c; c = c->super) {
    if (Method* m = c->declared_method(n, d)) return m;
  }
  return find_in_superinterfaces(this, n, d);
}

Method* Class::find_interface_method(std::string_view n, std::string_view d) {
  if (Method* m = declared_method(n, d)) return m;
  // Public instance methods of Object are members of every interface.
  Class* object = this;
  while (object->super) object = object->super;
  if (Method* m = object->declared_method(n, d); m && (m->access & acc::kPublic) && !m->is_static()) return m;
  return find_in_superinterfaces(this, n, d);
}

Method* Class::select_virtual(std::string_view n, std::string_view d) {
  for (Class* c = this; c; c = c->super) {
    Method* m = c->declared_method(n, d);
    if (m && !m->is_static() && !m->is_abstract()) return m;
  }
  return nullptr;
}

bool Class::is_subclass_of(const Class* other) const {
  for (const Class* c = this; c; c = c->super) {
    if (c == other) return true;
  }
  return false;
}

bool Class::implements(const Class* iface) const {
  for (const Class* c = this; c; c = c->super) {
    for (const Class* i : c->interfaces) {
      if (i == iface || i->implements(iface)) return true;
    }
  }
  return false;
}

bool Class::is_assignable_to(const Class* target) const {
  if (this == target) return true;
  if (is_array) {
    if (!target->is_array) {
      // Arrays are Objects, Cloneables and Serializables.
      return target->super == nullptr || target->name == "java/lang/Cloneable" ||
             target->name == "java/io/Serializable";
    }
    if (elem != 'L' && elem != '[') return false;  // primitive arrays match only exactly
    if (target->elem != 'L' && target->elem != '[') return false;
    return component->is_assignable_to(target->component);
  }
  if (target->is_interface()) return implements(target);
  if (target->is_array) return false;
  return is_subclass_of(target);
}

std::string Class::java_name() const {
  std::string s = name;
  std::replace(s.begin(), s.end(), '/', '.');
  return s;
}

}  // namespace minijvm
