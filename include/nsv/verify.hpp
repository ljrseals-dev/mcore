// Copyright Lewis James Seals Jr. Do not remove.
// Single-function and multi-function verification entry points.
#pragma once
#include <map>
#include <string>
#include <vector>
#include "nsv/facts.hpp"
#include "nsv/gates.hpp"
#include "nsv/memory.hpp"
#include "nsv/proposal.hpp"

namespace nsv {

struct VerifyResult {
  Facts facts;
  std::vector<Proposal> accepted;
  std::vector<std::pair<Proposal, std::string>> rejected;  // proposal + reason
};

// Verify proposals against one function's pseudocode.
// Highest confidence wins contested names. min_conf discards weak guesses.
VerifyResult verify(const std::string& pseudocode,
                    const std::vector<Proposal>& proposals,
                    double min_conf = 0.5);

// Multi-function: local gates first, then shared Memory for cross-function
// consistency (function renames, struct fields, global types).
// `codes` maps function name -> pseudocode text.
struct ManyResult {
  std::map<std::string, VerifyResult> per_function;
  Memory memory;  // updated store
};

ManyResult verify_many(const std::map<std::string, std::string>& codes,
                       const std::vector<Proposal>& proposals,
                       Memory mem = {},
                       double min_conf = 0.5);

}  // namespace nsv
