// Field and method descriptors (JVMS 4.3).
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace minijvm {

// The first character of a field descriptor identifies its kind.
// 'B' byte, 'C' char, 'D' double, 'F' float, 'I' int, 'J' long, 'S' short,
// 'Z' boolean, 'L' class reference, '[' array reference, 'V' void (returns only).
inline bool is_reference_type(char c) { return c == 'L' || c == '['; }

// Two operand-stack / local-variable slots for long and double, one otherwise.
inline int slot_size(char c) { return (c == 'J' || c == 'D') ? 2 : 1; }

struct MethodDescriptor {
  std::vector<std::string> params;  // field descriptors of each parameter
  std::string ret;                  // field descriptor, or "V"
  int arg_slots = 0;                // slots for the parameters (no receiver)
};

// Length of the field descriptor starting at s[pos], or 0 if it is invalid.
size_t field_descriptor_length(std::string_view s, size_t pos);

bool is_valid_field_descriptor(std::string_view s);

// Parses "(IJLjava/lang/String;)V". Returns nullopt if malformed.
std::optional<MethodDescriptor> parse_method_descriptor(std::string_view s);

// Valid binary class name in internal form ("java/lang/Object") or an array
// descriptor ("[I", "[Ljava/lang/String;"), as allowed in CONSTANT_Class.
bool is_valid_class_name(std::string_view s);

// Valid unqualified name of a field or method (JVMS 4.2.2). Method names may
// also be <init> or <clinit>.
bool is_valid_member_name(std::string_view s, bool is_method);

}  // namespace minijvm
