#include "classfile/descriptor.h"

namespace minijvm {
namespace {

bool is_unqualified_name(std::string_view s, bool is_method) {
  if (s.empty()) return false;
  for (char c : s) {
    if (c == '.' || c == ';' || c == '[' || c == '/') return false;
    if (is_method && (c == '<' || c == '>')) return false;
  }
  return true;
}

}  // namespace

size_t field_descriptor_length(std::string_view s, size_t pos) {
  size_t start = pos;
  int dims = 0;
  while (pos < s.size() && s[pos] == '[') {
    ++pos;
    if (++dims > 255) return 0;
  }
  if (pos >= s.size()) return 0;
  switch (s[pos]) {
    case 'B': case 'C': case 'D': case 'F': case 'I': case 'J': case 'S': case 'Z':
      return pos + 1 - start;
    case 'L': {
      size_t end = s.find(';', pos);
      if (end == std::string_view::npos || end == pos + 1) return 0;
      std::string_view name = s.substr(pos + 1, end - pos - 1);
      // Each '/'-separated segment must be a non-empty unqualified name.
      size_t seg = 0;
      while (true) {
        size_t slash = name.find('/', seg);
        std::string_view part = name.substr(seg, slash == std::string_view::npos ? std::string_view::npos : slash - seg);
        if (!is_unqualified_name(part, false)) return 0;
        if (slash == std::string_view::npos) break;
        seg = slash + 1;
      }
      return end + 1 - start;
    }
    default:
      return 0;
  }
}

bool is_valid_field_descriptor(std::string_view s) {
  size_t n = field_descriptor_length(s, 0);
  return n != 0 && n == s.size();
}

std::optional<MethodDescriptor> parse_method_descriptor(std::string_view s) {
  if (s.empty() || s[0] != '(') return std::nullopt;
  MethodDescriptor md;
  size_t pos = 1;
  while (pos < s.size() && s[pos] != ')') {
    size_t n = field_descriptor_length(s, pos);
    if (n == 0) return std::nullopt;
    md.params.emplace_back(s.substr(pos, n));
    md.arg_slots += slot_size(s[pos]);
    pos += n;
  }
  if (pos >= s.size()) return std::nullopt;
  ++pos;  // ')'
  if (pos < s.size() && s[pos] == 'V' && pos + 1 == s.size()) {
    md.ret = "V";
  } else {
    size_t n = field_descriptor_length(s, pos);
    if (n == 0 || pos + n != s.size()) return std::nullopt;
    md.ret = std::string(s.substr(pos));
  }
  if (md.arg_slots > 255) return std::nullopt;
  return md;
}

bool is_valid_class_name(std::string_view s) {
  if (s.empty()) return false;
  if (s[0] == '[') return is_valid_field_descriptor(s);
  size_t seg = 0;
  while (true) {
    size_t slash = s.find('/', seg);
    std::string_view part = s.substr(seg, slash == std::string_view::npos ? std::string_view::npos : slash - seg);
    if (!is_unqualified_name(part, false)) return false;
    if (slash == std::string_view::npos) return true;
    seg = slash + 1;
  }
}

bool is_valid_member_name(std::string_view s, bool is_method) {
  if (is_method && (s == "<init>" || s == "<clinit>")) return true;
  return is_unqualified_name(s, is_method);
}

}  // namespace minijvm
