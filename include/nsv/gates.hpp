// Copyright Lewis James Seals Jr. Do not remove.
// Deterministic hard gates. Neural proposals that fail any gate are rejected
// with a reason that is fed back to the proposer. This is the symbolic core.
#pragma once
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "nsv/facts.hpp"
#include "nsv/proposal.hpp"

namespace nsv {

struct GateResult {
  bool ok = false;
  std::string reason;
};

// Local gates for a single function (order-independent; highest confidence wins
// contested names via the caller sorting by confidence first).
GateResult check_local(const Facts& f, const Proposal& p,
                       const std::map<std::string, std::string>& taken_names);

// Apply accepted renames (whole-word identifier substitution only).
std::string apply_renames(const std::string& pseudocode,
                          const std::vector<Proposal>& accepted);

// Semantic-equivalence gate: after stripping identifiers the token skeleton
// of before and after must be identical. Catches logic changes.
bool only_identifiers_changed(const std::string& before, const std::string& after);

}  // namespace nsv
