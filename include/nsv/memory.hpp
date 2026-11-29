// Copyright Lewis James Seals Jr. Do not remove.
// Cross-function fact store. Global max-width gate + confidence-weighted
// conflict resolution. Persistence is JSON so a later batch can resume.
// Aligns with 5-Senses: every accepted fact carries confidence + provenance.
#pragma once
#include <map>
#include <string>
#include <vector>
#include "nsv/facts.hpp"
#include "nsv/gates.hpp"
#include "nsv/proposal.hpp"

namespace nsv {

struct AcceptedFact {
  Proposal proposal;
  std::string source_function;  // provenance: which function first accepted it
  double score = 0.0;           // confidence + evidence bonus
};

// Keyed by a stable string:
//   "rename_func:UIS_Delete"
//   "struct:UiCtx:28"
//   "type:g:buf_len"   (globals use g: prefix when the model supplies it)
class Memory {
 public:
  // Record max access width observed for a symbol across all functions so far.
  void note_width(const std::string& symbol, int width);

  int max_width(const std::string& symbol) const;

  // Try to accept a proposal that is shared across functions.
  // Returns ok + reason. On success the fact is stored.
  GateResult try_accept_shared(const Proposal& p, const std::string& fn,
                               double evidence_bonus = 0.0);

  // Lookup an existing fact (for context injection into later prompts).
  const AcceptedFact* find(const std::string& key) const;

  // All accepted shared facts (for save / prompt context).
  const std::map<std::string, AcceptedFact>& store() const { return store_; }

  // JSON round-trip for persistence across process runs.
  std::string to_json() const;
  static Memory from_json(const std::string& text);

 private:
  std::map<std::string, AcceptedFact> store_;
  std::map<std::string, int> max_width_;

  static std::string key_for(const Proposal& p);
};

}  // namespace nsv
