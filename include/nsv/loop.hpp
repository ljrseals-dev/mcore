// Copyright Lewis James Seals Jr. Do not remove.
// Feedback loop: LLM proposer <-> deterministic verifier.
// Pluggable model via a simple function object (compatible with coding-agent
// Provider by wrapping Turn.text). Stops when no new proposals are accepted
// or after max_rounds. Semantic gate is asserted before return.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "nsv/memory.hpp"
#include "nsv/proposal.hpp"
#include "nsv/verify.hpp"

namespace nsv {

// model_fn(prompt) -> raw model text (must contain a JSON object).
using ModelFn = std::function<std::string(const std::string& prompt)>;

struct LoopConfig {
  std::string system_prompt;
  std::string context;          // optional extra context
  int max_rounds = 3;
  double min_conf = 0.5;
};

struct LoopResult {
  std::vector<Proposal> accepted;
  std::vector<std::pair<Proposal, std::string>> rejected;  // with reasons
  std::string rewritten;        // pseudocode after accepted renames
  int rounds = 0;
};

// Single-function loop (original driver.py contract).
LoopResult run_loop(const std::string& code, ModelFn model,
                    const LoopConfig& cfg = {});

struct ManyLoopResult {
  std::map<std::string, std::string> rewritten;  // fn -> rewritten code
  std::vector<Proposal> accepted;
  std::vector<std::pair<Proposal, std::string>> rejected;
  Memory memory;
  int rounds = 0;
};

// Multi-function loop with shared Memory (driver_many.py contract).
ManyLoopResult run_many(const std::map<std::string, std::string>& codes,
                        ModelFn model,
                        Memory mem = {},
                        const LoopConfig& cfg = {});

// Build the user prompt from the template (pseudocode + context + feedback).
std::string build_user_prompt(const std::string& code,
                              const std::string& context,
                              const std::vector<std::string>& feedback_lines);

}  // namespace nsv
