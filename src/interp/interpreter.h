// The bytecode interpreter.
//
// Java calls do not recurse in C++: each Thread owns one contiguous slot
// stack and a vector of frames, and a single dispatch loop pushes and pops
// frames. A callee's locals start where the caller pushed the arguments, so
// arguments are never copied. The C++ stack only grows when the VM itself
// must run Java code to completion (main, and <clinit> triggered in the middle
// of an instruction), which is bounded by the number of classes.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "runtime/class.h"
#include "runtime/vm.h"

namespace minijvm {

struct Frame {
  Method* method;
  Slot* locals;  // max_locals slots; arguments first
  Slot* stack;   // operand stack base, just above the locals
  Slot* sp;      // saved operand stack top while this frame is not running
  uint32_t pc;   // saved pc: the current instruction (an invoke, for callers)
};

class Thread {
 public:
  Thread(Vm& vm, size_t stack_slots, size_t max_frames);

  Vm& vm;
  std::unique_ptr<Slot[]> stack;
  Slot* stack_end;
  std::vector<Frame> frames;
  size_t max_frames;

  // The first free slot: just above the top frame's operand stack.
  Slot* top() const;
};

// Unwinds to the launcher when the program calls System.exit.
struct ExitRequest {
  int status;
};

// Runs a method to completion and returns its result. args holds
// m->arg_slots slots (receiver first). Throws JavaException for uncaught
// exceptions, with frames already unwound.
Slot invoke_method(Thread& t, Method* m, const Slot* args);

// JVMS 5.5 initialisation: superclass first, then ConstantValue statics,
// then <clinit>. No-op if initialised or being initialised.
void initialize_class(Thread& t, Class* c);

// Loads the main class, initialises it and runs main(String[]). Uncaught
// Java exceptions are printed to stderr as java prints them (exit code 1).
// VM errors (unsupported features) propagate as VmError.
int run_main(Vm& vm, const std::string& main_class, const std::vector<std::string>& args);

// Registers all natives minilib needs. Called by run_main and tests.
void register_builtin_natives(Vm& vm);

}  // namespace minijvm
