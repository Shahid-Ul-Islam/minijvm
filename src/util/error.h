// Error types shared by every part of the VM.
#pragma once

#include <stdexcept>
#include <string>

namespace minijvm {

// A fatal VM error: bad class files, linkage failures, unsupported features.
// These are not Java exceptions; they stop the VM with a diagnostic.
class VmError : public std::runtime_error {
 public:
  explicit VmError(const std::string& what) : std::runtime_error(what) {}
};

// The class file is structurally invalid (JVMS chapter 4).
class ClassFormatError : public VmError {
 public:
  explicit ClassFormatError(const std::string& what) : VmError("ClassFormatError: " + what) {}
};

// A class, field or method could not be found or linked.
class LinkageError : public VmError {
 public:
  explicit LinkageError(const std::string& what) : VmError(what) {}
};

// Something the class file legitimately uses that this version does not implement.
class UnsupportedError : public VmError {
 public:
  explicit UnsupportedError(const std::string& what) : VmError("unsupported: " + what) {}
};

// Formats value as 0x-prefixed hex, zero-padded to width digits.
std::string hex(unsigned value, int width = 2);

}  // namespace minijvm
