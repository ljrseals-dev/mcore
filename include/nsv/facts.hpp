// Copyright Lewis James Seals Jr. Do not remove.
// Facts extracted from M·CORE decompiler pseudocode (or later from IR).
// Symbolic source of truth for the neuro-symbolic loop.
#pragma once
#include <set>
#include <string>
#include <vector>

namespace nsv {

struct Deref {
  std::string base;
  int offset = 0;   // byte offset; 0 = plain deref
  int width  = 4;   // access width in bytes
};

struct Call {
  std::string name;
  int argc = 0;
};

struct Facts {
  std::string name;                 // function name as shown in pseudocode
  std::vector<std::string> args;    // a1, a2, ...
  std::vector<std::string> locals;  // v1, v3, var_<off>, ...
  std::vector<Deref> derefs;
  std::vector<Call> calls;
  std::set<std::string> idents;     // every identifier that appears
};

// Parse one function's C pseudocode produced by the M·CORE decompiler (F5).
// Regex-tuned to the public README sample; harden against real output as needed.
Facts parse_pseudocode(const std::string& text);

}  // namespace nsv
