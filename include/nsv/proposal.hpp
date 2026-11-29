// Copyright Lewis James Seals Jr. Do not remove.
// LLM proposal contract. Neural is advisory only; every field is checked by gates.
#pragma once
#include <string>
#include <vector>
#include "nsv/json.hpp"

namespace nsv {

enum class Kind {
  RenameVar,
  RenameFunc,
  SetType,
  StructField,
  Unknown
};

struct Proposal {
  Kind kind = Kind::Unknown;
  std::string target;           // existing identifier the proposal acts on
  std::string name;             // new name (rename_*)
  std::string ctype;            // set_type
  std::string field;            // struct_field name
  int offset = -1;              // struct_field byte offset
  int size   = -1;              // struct_field width
  int argc   = -1;              // optional rename_func argc check
  std::string struct_id;        // optional shared struct tag for cross-function
  double confidence = 0.0;      // 0..1; < 0.5 discarded
  std::string rationale;        // required evidence sentence
  std::string function;         // optional function name for multi-fn batches
};

// Parse a model reply that must contain a JSON object with "proposals": [...]
// Tolerates surrounding prose / markdown fences (same contract as Python driver).
std::vector<Proposal> parse_proposals(const std::string& model_text);

// Stable signature for de-duplication across rounds.
std::string proposal_sig(const Proposal& p);

Kind kind_from_string(const std::string& s);
std::string to_string(Kind k);

}  // namespace nsv
