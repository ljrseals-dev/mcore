// Copyright Lewis James Seals Jr. Do not remove.
#include "cma/exercise.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <regex>
#include <sstream>
#include <unistd.h>
#include "cma/shell.hpp"
namespace cma {
namespace fs = std::filesystem;
const char* mini_header_text();
namespace {
std::string slurp(const fs::path& p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
void put(const fs::path& p, const std::string& c) { fs::create_directories(p.parent_path()); std::ofstream(p, std::ios::binary) << c; }
std::string lower(std::string s) { for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; }
int clamp5(int v) { return std::max(1, std::min(5, v)); }
struct Tmp { fs::path p; Tmp() { std::string t = (fs::temp_directory_path() / "cma-ex-XXXXXX").string(); p = mkdtemp(t.data()); } ~Tmp() { std::error_code ec; fs::remove_all(p, ec); } };

std::string compile_cmd(const Exercise& ex, const fs::path& src, const fs::path& extra_inc, const fs::path& main_file, const fs::path& out) {
  std::string c = "timeout 120 g++ -std=c++20 -Wall -Wextra -g -O0 -pthread -fsanitize=" + ex.sanitizer + " -fno-omit-frame-pointer -I " + shell_quote(src.string());
  if (!extra_inc.empty()) c += " -I " + shell_quote(extra_inc.string());
  return c + " " + shell_quote(main_file.string()) + " -o " + shell_quote(out.string());
}
ExecResult run_bin(const fs::path& bin) {
  return exec_shell("env ASAN_OPTIONS=detect_leaks=0 TSAN_OPTIONS=halt_on_error=0 UBSAN_OPTIONS=halt_on_error=1 timeout 60 " + shell_quote(bin.string()), 1 << 20);
}
bool sanitizer_text(const std::string& s) { return s.find("Sanitizer") != std::string::npos || s.find("runtime error:") != std::string::npos; }

std::vector<ExFile> mutated(const Exercise& ex, const Replace& r) {
  auto files = ex.reference;
  for (auto& f : files) if (f.path == r.path) { auto p = f.content.find(r.from); if (p != std::string::npos) f.content.replace(p, r.from.size(), r.to); }
  return files;
}
}  // namespace

const Exercise* exercise_by_id(int id) { for (auto& e : exercise_bank()) if (e.id == id) return &e; return nullptr; }
const Exercise* exercise_for_kind(ExerciseKind k) { for (auto& e : exercise_bank()) if (e.kind == k) return &e; return nullptr; }

FnMetrics measure_functions(const std::string& in) {
  std::string s = in;
  for (size_t i = 0; i < s.size(); ++i) {  // blank out comments and literals, keep newlines
    if (s[i] == '/' && i + 1 < s.size() && s[i + 1] == '/') { while (i < s.size() && s[i] != '\n') s[i++] = ' '; --i; }
    else if (s[i] == '/' && i + 1 < s.size() && s[i + 1] == '*') { s[i] = s[i + 1] = ' '; i += 2; while (i + 1 < s.size() && !(s[i] == '*' && s[i + 1] == '/')) { if (s[i] != '\n') s[i] = ' '; ++i; } if (i + 1 < s.size()) s[i] = s[i + 1] = ' '; ++i; }
    else if (s[i] == '"' || s[i] == '\'') { char q = s[i]; ++i; while (i < s.size() && s[i] != q) { if (s[i] == '\\' && i + 1 < s.size()) s[i++] = ' '; if (s[i] != '\n') s[i] = ' '; ++i; } }
  }
  FnMetrics best; int depth = 0, fn_depth = 0, line = 1, start = 0, cx = 0; bool in_fn = false; std::string last;
  for (size_t i = 0; i < s.size(); ++i) {
    char c = s[i];
    if (c == '\n') { ++line; continue; }
    if (std::isspace(static_cast<unsigned char>(c))) continue;
    if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
      size_t j = i; while (j < s.size() && (std::isalnum(static_cast<unsigned char>(s[j])) || s[j] == '_')) ++j;
      std::string w = s.substr(i, j - i);
      if (in_fn && (w == "if" || w == "for" || w == "while" || w == "case" || w == "catch")) ++cx;
      last = w; i = j - 1; continue;
    }
    if (in_fn && ((c == '&' && i + 1 < s.size() && s[i + 1] == '&') || (c == '|' && i + 1 < s.size() && s[i + 1] == '|'))) { ++cx; ++i; last = "op"; continue; }
    if (in_fn && c == '?') ++cx;
    if (c == '{') {
      if (!in_fn && (last == ")" || last == "const" || last == "noexcept" || last == "override")) { in_fn = true; fn_depth = depth; start = line; cx = 1; }
      ++depth;
    } else if (c == '}') {
      --depth;
      if (in_fn && depth == fn_depth) { in_fn = false; best.complexity = std::max(best.complexity, cx); best.lines = std::max(best.lines, line - start + 1); }
    }
    last = std::string(1, c);
  }
  return best;
}

HiddenResult run_hidden(const Exercise& ex, const fs::path& src_dir) {
  HiddenResult r; Tmp t;
  for (auto& h : ex.hidden) put(t.p / h.path, h.content);
  auto bin = t.p / "bin";
  auto c = exec_shell(compile_cmd(ex, src_dir, {}, t.p / "hidden_main.cpp", bin), 1 << 20);
  r.log = c.output;
  std::istringstream ci(c.output);
  for (std::string l; std::getline(ci, l);) if (l.find("warning:") != std::string::npos && l.find("/src/") != std::string::npos) ++r.warnings;
  if (c.exit_code != 0) return r;
  r.compiled = true;
  auto o = run_bin(bin);
  r.log += o.output; r.ran = o.exit_code == 0 || o.output.find("SUMMARY") != std::string::npos;
  r.sanitizer_hit = sanitizer_text(o.output);
  std::istringstream in(o.output);
  for (std::string l; std::getline(in, l);) {
    int p = 0, n = 0;
    if (std::sscanf(l.c_str(), "SUMMARY %d/%d", &p, &n) == 2) { r.passed = p; r.total = n; }
  }
  return r;
}

void start_exercise(const Exercise& ex, const fs::path& dir) {
  if (fs::exists(dir / ".cma_exercise")) throw std::runtime_error("directory already holds an exercise (refusing to overwrite your work)");
  fs::create_directories(dir);
  put(dir / "brief.md", "# " + ex.title + "\n\n" + ex.brief + "\n");
  for (auto& f : ex.starter) put(dir / f.path, f.content);
  if (ex.grade == GradeKind::Code) {
    put(dir / "tests/mini.hpp", mini_header_text());
    put(dir / "tests/learner_tests.cpp", "// Write YOUR tests here. They must pass on your solution and FAIL on faulty implementations.\n#include \"mini.hpp\"\n#include \"" + ex.header + "\"\n\nint main() {\n  // CHECK(...);\n  return TESTS_DONE();\n}\n");
  }
  put(dir / ".cma_exercise", std::to_string(ex.id));
  put(dir / ".cma_state", "0");
}
const Exercise* exercise_in(const fs::path& dir) {
  std::ifstream f(dir / ".cma_exercise"); int id = 0;
  if (!(f >> id)) return nullptr;
  return exercise_by_id(id);
}

static Grade grade_findings(const Exercise& ex, const fs::path& dir) {
  Grade g; std::string target = slurp(dir / ex.target_file), text = slurp(dir / "findings.md");
  std::vector<int> dline;
  for (auto& d : ex.defects) { int ln = 0, n = 0; std::istringstream in(target); for (std::string l; std::getline(in, l);) { ++n; if (!ln && l.find(d.anchor) != std::string::npos) ln = n; } dline.push_back(ln); }
  static const std::regex re(R"(^\s*[-*]?\s*[Ll]?(\d+)\s*[:\-]\s*(.+)$)");
  std::vector<bool> found(ex.defects.size(), false);
  int fp = 0, mentions_test = 0, matched = 0; size_t len_sum = 0, n_find = 0;
  std::istringstream in(text);
  for (std::string l; std::getline(in, l);) {
    std::smatch m; if (l.rfind("#", 0) == 0 || !std::regex_match(l, m, re)) continue;
    int ln = std::stoi(m[1]); std::string body = lower(m[2]); ++n_find; len_sum += body.size();
    bool hit = false;
    for (size_t i = 0; i < ex.defects.size() && !hit; ++i) {
      if (found[i] || std::abs(ln - dline[i]) > 1) continue;
      for (auto& k : ex.defects[i].keywords) if (body.find(k) != std::string::npos) { found[i] = hit = true; break; }
    }
    if (hit) { ++matched; if (body.find("test") != std::string::npos) ++mentions_test; } else ++fp;
  }
  int total = static_cast<int>(ex.defects.size()), sec_total = 0, sec_found = 0, ok = 0;
  for (size_t i = 0; i < ex.defects.size(); ++i) { if (found[i]) ++ok; if (ex.defects[i].security) { ++sec_total; if (found[i]) ++sec_found; } }
  g.s.correctness = clamp5(1 + static_cast<int>(std::lround(4.0 * ok / total)) - (fp > 2 ? 1 : 0));
  g.s.security = sec_total ? clamp5(1 + static_cast<int>(std::lround(4.0 * sec_found / sec_total))) : 5;
  g.s.testing = matched ? clamp5(1 + static_cast<int>(std::lround(4.0 * mentions_test / matched))) : 1;
  size_t avg = n_find ? len_sum / n_find : 0;   // heuristic: substantive explanations, not one-word labels
  g.s.clarity = avg >= 60 ? 5 : avg >= 40 ? 4 : avg >= 25 ? 3 : avg >= 10 ? 2 : 1;
  g.report = "defects found: " + std::to_string(ok) + "/" + std::to_string(total) + " (security " + std::to_string(sec_found) + "/" + std::to_string(sec_total) +
             "), false positives: " + std::to_string(fp) + ", findings: " + std::to_string(n_find) + "\nclarity is a heuristic (explanation length); testing = findings that say how to test them.\nMissed defects are not revealed; ask for a hint.\n";
  return g;
}

Grade grade_exercise(const Exercise& ex, const fs::path& dir) {
  if (ex.grade == GradeKind::Findings) return grade_findings(ex, dir);
  Grade g; std::ostringstream rep; fs::path src = dir / "src";
  auto H = run_hidden(ex, src);
  if (!H.compiled) { g.s = {1, 1, 1, 1}; g.report = "hidden tests did not compile against your src/ (fix compile errors first):\n" + H.log.substr(0, 2000); return g; }
  rep << "hidden tests: " << H.passed << "/" << H.total << (H.ran ? "" : "  (crashed or timed out)") << (H.sanitizer_hit ? "  [SANITIZER FINDING]" : "") << "\n";
  { std::istringstream in(H.log); for (std::string l; std::getline(in, l);) if (l.rfind("CASE ", 0) == 0 && l.find(" FAIL") != std::string::npos) rep << "  " << l << "\n"; }
  if (H.sanitizer_hit) { auto p = H.log.find("Sanitizer"); if (p == std::string::npos) p = H.log.find("runtime error:"); rep << "  " << H.log.substr(p > 40 ? p - 20 : 0, 300) << "\n"; }
  g.s.correctness = (!H.ran || H.total == 0) ? 1 : clamp5(1 + static_cast<int>(4.0 * H.passed / H.total));
  g.s.security = H.sanitizer_hit ? ((ex.security_focus || ex.sanitizer == "thread") ? 1 : 2) : 5;

  // testing: learner tests must pass on their solution and kill faulty implementations
  fs::path lt = dir / "tests/learner_tests.cpp"; std::string lt_text = fs::exists(lt) ? slurp(lt) : "";
  size_t checks = 0;   // count CHECK( outside // comments
  { std::istringstream in(lt_text); for (std::string l; std::getline(in, l);) { auto c = l.find("//"); if (c != std::string::npos) l = l.substr(0, c); for (size_t p = l.find("CHECK("); p != std::string::npos; p = l.find("CHECK(", p + 1)) ++checks; } }
  if (checks == 0) { g.s.testing = 1; rep << "tests: none written in tests/learner_tests.cpp\n"; }
  else {
    Tmp t; auto bin = t.p / "own";
    auto c = exec_shell(compile_cmd(ex, src, dir / "tests", lt, bin), 1 << 20);
    if (c.exit_code != 0) { g.s.testing = 1; rep << "tests: do not compile:\n" << c.output.substr(0, 800) << "\n"; }
    else if (run_bin(bin).exit_code != 0) { g.s.testing = 1; rep << "tests: your tests FAIL on your own solution\n"; }
    else {
      int killed = 0, n = static_cast<int>(ex.mutants.size());
      for (size_t i = 0; i < ex.mutants.size(); ++i) {
        Tmp m; for (auto& f : mutated(ex, ex.mutants[i])) put(m.p / f.path, f.content);
        auto mb = m.p / "mut"; auto mc = exec_shell(compile_cmd(ex, m.p / "src", dir / "tests", lt, mb), 1 << 20);
        if (mc.exit_code == 0 && run_bin(mb).exit_code != 0) ++killed;
      }
      int sc = 1 + static_cast<int>(std::lround(4.0 * killed / std::max(1, n)));
      if (checks < 3) sc = std::min(sc, 2);
      g.s.testing = clamp5(sc);
      rep << "tests: " << checks << " checks; killed " << killed << "/" << n << " faulty implementations\n";
    }
  }
  // clarity: heuristic (warnings, function size, and for refactors complexity reduction)
  std::string all, orig;
  if (fs::exists(src)) for (auto& e : fs::recursive_directory_iterator(src)) if (e.is_regular_file()) all += slurp(e.path()) + "\n";
  for (auto& f : ex.starter) if (f.path.rfind("src/", 0) == 0) orig += f.content + "\n";
  auto m = measure_functions(all), o = measure_functions(orig);
  int cl = 5 - std::min(2, H.warnings) - (m.lines > 50 ? 1 : 0) - (m.lines > 80 ? 1 : 0);
  if (ex.refactor) {
    if (all == orig) cl = 1;
    else { double ratio = o.complexity ? static_cast<double>(m.complexity) / o.complexity : 1.0; cl = std::min(cl, ratio <= 0.5 ? 5 : ratio <= 0.75 ? 4 : ratio < 1.0 ? 3 : 2); rep << "complexity: worst function " << o.complexity << " -> " << m.complexity << "\n"; }
  }
  g.s.clarity = clamp5(cl);
  rep << "clarity is a heuristic: " << H.warnings << " warning(s), longest function " << m.lines << " lines.\n";
  g.report = rep.str();
  return g;
}

std::string next_hint(const Exercise& ex, const fs::path& dir) {
  int level = 0; { std::ifstream f(dir / ".cma_state"); f >> level; }
  level = std::min(3, level + 1); put(dir / ".cma_state", std::to_string(level));
  if (level <= 2 && static_cast<size_t>(level) <= ex.hints.size()) return "Hint " + std::to_string(level) + ": " + ex.hints[level - 1];
  std::string sol;
  if (ex.grade == GradeKind::Findings) {
    std::string target = ex.starter.empty() ? "" : ex.starter[0].content;
    for (auto& d : ex.defects) { int n = 0, ln = 0; std::istringstream in(target); for (std::string l; std::getline(in, l);) { ++n; if (!ln && l.find(d.anchor) != std::string::npos) ln = n; }
      sol += "line " + std::to_string(ln) + ": " + d.anchor + "   (" + (d.security ? "security; " : "") + "keywords: " + d.keywords[0] + ")\n"; }
    put(dir / "SOLUTION/defects.md", sol);
  } else { for (auto& f : ex.reference) { put(dir / "SOLUTION" / fs::path(f.path).filename(), f.content); sol += "--- " + f.path + "\n" + f.content; } }
  return "Hint 3 (solution) written to SOLUTION/\n" + sol;
}
}  // namespace cma
