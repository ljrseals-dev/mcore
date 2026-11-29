// Copyright Lewis James Seals Jr. Do not remove.
#include "cma/agent.hpp"
#include <fstream>
#include <map>
namespace cma {
namespace fs = std::filesystem;
std::optional<Mode> parse_mode(const std::string& s) {
  if (s == "training") return Mode::Training;
  if (s == "builder") return Mode::Builder;
  if (s == "critic") return Mode::Critic;
  if (s == "research") return Mode::Research;
  return std::nullopt;
}
std::string to_string(Mode m) {
  switch (m) { case Mode::Training: return "training"; case Mode::Builder: return "builder";
               case Mode::Critic: return "critic"; case Mode::Research: return "research"; }
  return "?";
}
bool tool_allowed(Mode m, const std::string& t) {
  if (t == "read_file" || t == "list_dir") return true;
  if (t == "run_command") return m == Mode::Builder || m == Mode::Critic;
  if (t == "write_file") return m == Mode::Builder;
  return false;
}
std::string RunReport::evidence_summary() const {
  std::string s = "EVIDENCE (from the tool log; model claims are not evidence):\n";
  if (evidence.empty()) return s + "- nothing was run, read or written\n";
  for (auto& e : evidence) {
    s += std::string("- ") + (e.ok ? "OK   " : "FAIL ") + e.tool + " " + e.detail;
    if (e.tool == "run_command") s += " -> exit " + std::to_string(e.exit_code);
    s += "\n";
  }
  return s;
}
std::string Agent::build_system_prompt(const std::string& task) const {
  std::string s = prompt_ + "\n\n# Mode: " + to_string(cfg_.mode) + "\n";
  auto picked = select_skills(skills_, task, 3);
  if (!picked.empty()) s += "\n# Active skills\n";
  for (auto* k : picked) s += "\n## " + k->name + "\n" + k->body + "\n";
  return s;
}
static void write_blocker(const fs::path& dir, const std::string& task, const std::string& reason, const std::vector<Evidence>& ev) {
  if (dir.empty()) return;
  std::error_code ec; fs::create_directories(dir, ec);
  std::ofstream f(dir / "blocked.md", std::ios::app);
  f << "\n## " << task.substr(0, task.find('\n')) << "\n- reason: " << reason << "\n";
  size_t n = 0;
  for (auto it = ev.rbegin(); it != ev.rend() && n < 3; ++it, ++n)
    if (!it->ok) f << "- last failure: " << it->tool << " " << it->detail << "\n";
}
RunReport Agent::run(const std::string& task) {
  RunReport rep;
  std::vector<ChatMessage> msgs{{"user", task, "", {}}};
  std::string system = build_system_prompt(task);
  json::Array tools;
  const json::Value full_schema = ToolBox::schema();  // named: iterating a temporary's member dangles
  for (auto& t : full_schema.arr())
    if (tool_allowed(cfg_.mode, t.str_or("name"))) tools.push_back(t);
  json::Value tool_schema(std::move(tools));
  int consecutive = 0; std::map<std::string, int> seen;
  auto block = [&](std::string why) { rep.blocked = true; rep.blocked_reason = std::move(why); write_blocker(cfg_.notes_dir, task, rep.blocked_reason, rep.evidence); };
  for (int step = 1; step <= cfg_.max_steps && !rep.blocked; ++step) {
    rep.steps = step;
    Turn t = p_.complete(system, msgs, tool_schema);
    ChatMessage am{"assistant", t.text, "", t.calls};
    msgs.push_back(am);
    if (t.calls.empty()) { rep.finished = true; rep.final_text = t.text; return rep; }
    for (auto& c : t.calls) {
      std::string key = c.name + json::dump(c.args);
      if (++seen[key] > cfg_.max_identical_calls) { block("loop detected: identical tool call repeated: " + c.name); break; }
      ToolResult r;
      if (!tool_allowed(cfg_.mode, c.name)) r = {false, "tool '" + c.name + "' is not permitted in " + to_string(cfg_.mode) + " mode", 126};
      else r = tb_.dispatch(c.name, c.args);
      std::string detail = c.args.str_or(c.name == "run_command" ? "command" : "path");
      if (detail.size() > 120) detail = detail.substr(0, 120) + "...";
      rep.evidence.push_back({c.name, detail, r.ok, r.exit_code});
      msgs.push_back({"tool", r.output.empty() ? (r.ok ? "ok" : "failed") : r.output, c.id, {}});
      consecutive = r.ok ? 0 : consecutive + 1;
      if (consecutive >= cfg_.max_consecutive_failures) { block(std::to_string(consecutive) + " consecutive tool failures"); break; }
    }
  }
  if (!rep.finished && !rep.blocked) block("step budget exhausted (" + std::to_string(cfg_.max_steps) + ")");
  return rep;
}
}  // namespace cma
