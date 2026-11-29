// Copyright Lewis James Seals Jr. Do not remove.
#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include "cma/llm.hpp"
#include "cma/skills.hpp"
#include "cma/tools.hpp"
namespace cma {
enum class Mode { Training, Builder, Critic, Research };
std::optional<Mode> parse_mode(const std::string&);
std::string to_string(Mode);
// Training/Research are read-only (mentor must not do the learner's work); Critic may run tests but never writes.
bool tool_allowed(Mode, const std::string& tool);

struct AgentConfig {
  Mode mode = Mode::Builder;
  int max_steps = 30;
  int max_consecutive_failures = 3;   // bug-tracer: 3 failed attempts -> write blocker, stop
  int max_identical_calls = 3;        // loop guard
  std::filesystem::path notes_dir;    // blocked.md goes here
};
struct Evidence { std::string tool, detail; bool ok = false; int exit_code = 0; };
struct RunReport {
  bool finished = false, blocked = false;
  std::string final_text, blocked_reason;
  int steps = 0;
  std::vector<Evidence> evidence;
  std::string evidence_summary() const;  // built from the tool log, never from model claims
};
class Agent {
 public:
  Agent(Provider& p, ToolBox& tb, std::vector<Skill> skills, AgentConfig cfg, std::string mode_prompt)
      : p_(p), tb_(tb), skills_(std::move(skills)), cfg_(std::move(cfg)), prompt_(std::move(mode_prompt)) {}
  RunReport run(const std::string& task);
  std::string build_system_prompt(const std::string& task) const;
 private:
  Provider& p_; ToolBox& tb_; std::vector<Skill> skills_; AgentConfig cfg_; std::string prompt_;
};
}  // namespace cma
