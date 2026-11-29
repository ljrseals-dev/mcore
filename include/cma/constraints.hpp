// Copyright Lewis James Seals Jr. Do not remove.
#pragma once
#include <optional>
#include <string>
#include <vector>
namespace cma {
struct PatchCheckOptions {
  bool crypto_core = true;    // bug-tracer hard constraints: no new heap allocation in the crypto core
  bool forbid_stubs = true;   // real implementations, not placeholders
};
// Port of bug-tracer harness.py violations() plus stub detection. Returns human-readable violations.
std::vector<std::string> check_patch_constraints(const std::string& unified_diff, const PatchCheckOptions& = {});

// bug-tracer output contract: ONLY VULN / CAUSE / FIX / TEST, in that order, nothing before.
struct RoundReport { std::string vuln, cause, fix, test; };
std::optional<RoundReport> parse_round_report(const std::string& text);
}  // namespace cma
