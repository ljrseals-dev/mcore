// Copyright Lewis James Seals Jr. Do not remove.
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include "cma/agent.hpp"
#include "cma/anthropic.hpp"
#include "cma/exercise.hpp"
#include "cma/local.hpp"
#include "cma/prompts.hpp"
#include "cma/constraints.hpp"
#include "cma/git_safety.hpp"
#include "cma/mentor.hpp"
namespace fs = std::filesystem;
using namespace cma;
using Args = std::map<std::string, std::string>;

static std::string slurp(const fs::path& p, bool* ok = nullptr) {
  std::ifstream f(p, std::ios::binary); if (ok) *ok = static_cast<bool>(f);
  std::stringstream ss; ss << f.rdbuf(); return ss.str();
}
static Args parse_args(int argc, char** argv, int from) {
  Args a;
  for (int i = from; i < argc; ++i) {
    std::string k = argv[i];
    if (k.rfind("--", 0) != 0) { a["_"] += (a["_"].empty() ? "" : " ") + k; continue; }
    k = k.substr(2);
    if (i + 1 < argc && std::string(argv[i + 1]).rfind("--", 0) != 0) a[k] = argv[++i]; else a[k] = "1";
  }
  return a;
}
static std::string get(const Args& a, const char* k, const std::string& d = "") { auto it = a.find(k); return it == a.end() ? d : it->second; }

static int usage() {
  std::cerr <<
R"(cma - Code-Mentor-Agent (C++20 coding bot + engineering mentor)
  cma skills   [--skills DIR]
  cma today    [--date YYYY-MM-DD] [--exercises DIR] [--progress FILE]
  cma score    --progress FILE --id N --exercise TITLE --correctness N --clarity N --testing N --security N [--date D]
  cma exercise start [--id N | --date D] --dir DIR      generate today's exercise (planted bugs, hidden tests)
  cma exercise hint  --dir DIR                           hint ladder: 1 nudge, 2 clue, 3 solution
  cma exercise grade --dir DIR [--record --progress F]   compile, test, sanitize, mutate, score 1-5
  cma weekly   [--progress FILE]
  cma check-patch FILE [--general]          bug-tracer hard-constraint check on a unified diff
  cma check-report FILE                     validate VULN/CAUSE/FIX/TEST format
  cma run      --mode training|builder|critic|research --task TEXT --workdir DIR
               [--backend local|anthropic] [--local-url URL] [--model M] [--provider-cmd CMD | --script FILE]\n               default backend: local model server (offline); anthropic only if ANTHROPIC_API_KEY is set [--isolate] [--max-steps N] [--allow-commit] [--agents DIR] [--skills DIR]
  cma apply    --repo R --worktree W --branch B --approve     apply an isolated attempt to your tree
  cma discard  --repo R --worktree W --branch B               delete an isolated attempt
)";
  return 2;
}

static std::string mode_prompt(const std::string& dir, Mode m) {
  const char* f = m == Mode::Training ? "mentor.md" : m == Mode::Builder ? "coding-agent.md" : m == Mode::Critic ? "critic-agent.md" : "research-agent.md";
  bool ok = false; std::string s = slurp(fs::path(dir) / f, &ok);
  return ok ? s : builtin_prompt(m);
}

int main(int argc, char** argv) {
  if (argc < 2) return usage();
  std::string cmd = argv[1];
  Args a = parse_args(argc, argv, 2);
  try {
    if (cmd == "skills") {
      for (auto& s : load_skills(get(a, "skills", "skills"))) std::cout << s.name << "\t" << s.description.substr(0, 90) << "\n";
      return 0;
    }
    if (cmd == "today") {
      int y, m, d; std::string date = get(a, "date");
      if (date.size() != 10 || std::sscanf(date.c_str(), "%d-%d-%d", &y, &m, &d) != 3) {
        auto t = std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now());
        std::chrono::year_month_day ymd{t}; y = int(ymd.year()); m = int(unsigned(ymd.month())); d = int(unsigned(ymd.day()));
      }
      auto kind = exercise_for(weekday_of(y, m, d));
      std::cout << "# " << to_string(kind) << " (" << y << "-" << m << "-" << d << ")\n";
      Progress p = Progress::parse_markdown(slurp(get(a, "progress", "progress.md")));
      std::cout << "Difficulty: " << p.difficulty() << "/5" << (p.needs_remedial() ? "  [remedial practice due]" : "") << "\n\n";
      bool ok = false; std::string ex = slurp(fs::path(get(a, "exercises", "exercises")) / (exercise_file_stem(kind) + ".md"), &ok);
      std::cout << (ok ? ex : "(no exercise template found)\n");
      return 0;
    }
    if (cmd == "score") {
      std::string file = get(a, "progress", "progress.md"), start = "unknown"; bool ok = false;
      Progress p = Progress::parse_markdown(slurp(file, &ok), &start);
      SessionRecord r; r.id = std::stoi(get(a, "id", "0")); r.date = get(a, "date", "unspecified"); r.title = get(a, "exercise", "");
      r.s = {std::stoi(get(a, "correctness", "0")), std::stoi(get(a, "clarity", "0")), std::stoi(get(a, "testing", "0")), std::stoi(get(a, "security", "0"))};
      if (!r.s.valid() || r.id <= 0) { std::cerr << "scores must be 1..5 and --id > 0\n"; return 2; }
      p.add(r);
      std::ofstream(file) << p.render_markdown(start);
      std::cout << p.render_markdown(start);
      return 0;
    }
    if (cmd == "exercise") {
      std::string sub = get(a, "_"), dir = get(a, "dir", ".");
      if (sub == "start") {
        const Exercise* ex = nullptr;
        if (a.count("id")) ex = exercise_by_id(std::stoi(get(a, "id")));
        else {
          int y, m, d; std::string date = get(a, "date");
          if (date.size() != 10 || std::sscanf(date.c_str(), "%d-%d-%d", &y, &m, &d) != 3) {
            auto t = std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now()); std::chrono::year_month_day ymd{t};
            y = int(ymd.year()); m = int(unsigned(ymd.month())); d = int(unsigned(ymd.day()));
          }
          ex = exercise_for_kind(exercise_for(weekday_of(y, m, d)));
          if (!ex) { std::cout << "Today's session (Saturday design / Sunday your own repos) is graded manually: do the work, then `cma score`.\n"; return 0; }
        }
        if (!ex) { std::cerr << "unknown exercise id\n"; return 2; }
        start_exercise(*ex, dir);
        std::cout << "Started: " << ex->title << " in " << dir << "\n\n" << ex->brief << "\n";
        return 0;
      }
      const Exercise* ex = exercise_in(dir);
      if (!ex) { std::cerr << "no exercise in " << dir << " (run: cma exercise start --dir " << dir << ")\n"; return 2; }
      if (sub == "hint") { std::cout << next_hint(*ex, dir) << "\n"; return 0; }
      if (sub == "grade") {
        Grade g = grade_exercise(*ex, dir);
        std::cout << g.report << "\nSCORES correctness=" << g.s.correctness << " clarity=" << g.s.clarity << " testing=" << g.s.testing << " security=" << g.s.security << "\n";
        if (a.count("record")) {
          std::string file = get(a, "progress", "progress.md"), start = "unknown";
          Progress p = Progress::parse_markdown(slurp(file), &start);
          int id = p.records().empty() ? 1 : p.records().back().id + 1;
          p.add({id, get(a, "date", "unspecified"), ex->title, g.s});
          std::ofstream(file) << p.render_markdown(start);
          std::cout << "recorded in " << file << " (difficulty now " << p.difficulty() << "/5)\n";
        }
        return 0;
      }
      return usage();
    }
    if (cmd == "weekly") {
      std::cout << weekly_review(Progress::parse_markdown(slurp(get(a, "progress", "progress.md"))));
      return 0;
    }
    if (cmd == "check-patch") {
      bool ok = false; std::string diff = slurp(get(a, "_"), &ok);
      if (!ok) { std::cerr << "cannot read patch\n"; return 2; }
      PatchCheckOptions o; o.crypto_core = !a.count("general");
      auto v = check_patch_constraints(diff, o);
      for (auto& x : v) std::cout << "VIOLATION: " << x << "\n";
      if (v.empty()) std::cout << "OK\n";
      return v.empty() ? 0 : 1;
    }
    if (cmd == "check-report") {
      bool ok = false; std::string t = slurp(get(a, "_"), &ok);
      auto r = ok ? parse_round_report(t) : std::nullopt;
      std::cout << (r ? "OK\n" : "INVALID: need ONLY VULN/CAUSE/FIX/TEST in order\n");
      return r ? 0 : 1;
    }
    if (cmd == "apply" || cmd == "discard") {
      git::Attempt at{get(a, "repo"), get(a, "worktree"), get(a, "branch"), ""};
      std::string err;
      bool ok = cmd == "apply" ? git::apply_to_main(at, a.count("approve") > 0, &err) : git::discard_attempt(at, &err);
      std::cout << (ok ? "OK\n" : "FAILED: " + err + "\n");
      return ok ? 0 : 1;
    }
    if (cmd == "run") {
      auto mode = parse_mode(get(a, "mode", "builder"));
      if (!mode || get(a, "task").empty()) return usage();
      fs::path work = get(a, "workdir", ".");
      std::unique_ptr<Provider> prov;
      if (a.count("script")) prov = std::make_unique<ScriptedProvider>(ScriptedProvider::from_json(slurp(get(a, "script"))));
      else if (a.count("provider-cmd")) prov = std::make_unique<CommandProvider>(get(a, "provider-cmd"));
      else {
        // Offline-first: local model server unless an Anthropic key is set or --backend anthropic is given.
        auto ac = AnthropicProvider::config_from_env();
        std::string backend = get(a, "backend", ac.api_key.empty() ? "local" : "anthropic");
        if (backend == "anthropic") {
          if (a.count("model")) ac.model = get(a, "model");
          if (ac.api_key.empty()) { std::cerr << "ANTHROPIC_API_KEY is not set\n"; return 2; }
          prov = std::make_unique<AnthropicProvider>(ac);
        } else if (backend == "local") {
          auto lc = LocalProvider::config_from_env();
          if (a.count("model")) lc.model = get(a, "model");
          if (a.count("local-url")) lc.base_url = get(a, "local-url");
          prov = std::make_unique<LocalProvider>(lc);
        } else { std::cerr << "--backend must be local or anthropic\n"; return 2; }
      }

      git::Attempt attempt; bool isolated = false;
      if (a.count("isolate")) {
        if (*mode != Mode::Builder) { std::cerr << "--isolate is for builder mode\n"; return 2; }
        std::string err; auto at = git::begin_attempt(work, "run", &err);
        if (!at) { std::cerr << "cannot isolate: " << err << "\n"; return 1; }
        attempt = *at; isolated = true; work = at->worktree;
        std::cout << "isolated attempt: worktree=" << attempt.worktree.string() << " branch=" << attempt.branch << "\n";
      }
      ToolConfig tc; tc.policy.allow_commit = a.count("allow-commit") > 0;
      ToolBox tb{Sandbox(work), tc};
      AgentConfig cfg; cfg.mode = *mode; cfg.max_steps = std::stoi(get(a, "max-steps", "30")); cfg.notes_dir = tb.sandbox().root() / "notes";
      Agent agent(*prov, tb, load_skills(get(a, "skills", "skills")), cfg, mode_prompt(get(a, "agents", "agents"), *mode));
      RunReport rep = agent.run(get(a, "task"));
      std::cout << rep.final_text << "\n\n" << rep.evidence_summary();
      if (rep.blocked) std::cout << "BLOCKED: " << rep.blocked_reason << " (see notes/blocked.md)\n";
      if (isolated) {
        std::string err; std::string patch = git::attempt_patch(attempt, &err);
        std::cout << "\nattempt patch: " << patch.size() << " bytes. Your tree is untouched.\n  apply:   cma apply --repo " << attempt.repo.string() << " --worktree " << attempt.worktree.string() << " --branch " << attempt.branch << " --approve\n  discard: cma discard --repo " << attempt.repo.string() << " --worktree " << attempt.worktree.string() << " --branch " << attempt.branch << "\n";
      }
      return rep.finished && !rep.blocked ? 0 : 1;
    }
  } catch (const std::exception& e) { std::cerr << "error: " << e.what() << "\n"; return 1; }
  return usage();
}
