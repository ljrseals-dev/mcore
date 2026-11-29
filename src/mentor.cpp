// Copyright Lewis James Seals Jr. Do not remove.
#include "cma/mentor.hpp"
#include <algorithm>
#include <cstdio>
#include <sstream>
namespace cma {
ExerciseKind exercise_for(std::chrono::weekday wd) {
  switch (wd.c_encoding()) {   // 0 = Sunday
    case 1: return ExerciseKind::ReadCritique; case 2: return ExerciseKind::Build; case 3: return ExerciseKind::Refactor;
    case 4: return ExerciseKind::Debug; case 5: return ExerciseKind::SecurityReview; case 6: return ExerciseKind::SystemsDesign;
    default: return ExerciseKind::OwnRepos;
  }
}
std::string to_string(ExerciseKind k) {
  static const char* n[] = {"Read & critique", "Build (test-first)", "Refactor", "Debug", "Security review", "Systems/design", "Your repositories"};
  return n[static_cast<int>(k)];
}
std::string exercise_file_stem(ExerciseKind k) {
  static const char* n[] = {"mon", "tue", "wed", "thu", "fri", "sat", "sun"};
  return n[static_cast<int>(k)];
}
std::chrono::weekday weekday_of(int y, unsigned m, unsigned d) {
  return std::chrono::weekday{std::chrono::sys_days{std::chrono::year{y} / std::chrono::month{m} / std::chrono::day{d}}};
}
bool Scores::valid() const {
  for (int v : {correctness, clarity, testing, security}) if (v < 1 || v > 5) return false;
  return true;
}
bool Scores::all_at_least(int n) const { return correctness >= n && clarity >= n && testing >= n && security >= n; }

int Progress::difficulty() const {
  int d = kStartDifficulty, streak = 0;
  for (auto& r : recs_) {
    streak = r.s.all_at_least(4) ? streak + 1 : 0;
    if (streak == 3) { d = std::min(kMaxDifficulty, d + 1); streak = 0; }
  }
  return d;
}
bool Progress::needs_remedial() const {
  if (recs_.empty()) return false;
  auto& s = recs_.back().s;
  return std::min({s.correctness, s.clarity, s.testing, s.security}) <= 2;
}
std::vector<std::string> Progress::weaknesses(size_t n) const {
  struct Row { std::string name; double avg; int low; };
  std::vector<Row> rows{{"correctness", 0, 0}, {"clarity", 0, 0}, {"testing", 0, 0}, {"security", 0, 0}};
  if (recs_.empty()) return {};
  for (auto& r : recs_) {
    int v[4] = {r.s.correctness, r.s.clarity, r.s.testing, r.s.security};
    for (int i = 0; i < 4; ++i) { rows[i].avg += v[i]; if (v[i] <= 3) ++rows[i].low; }
  }
  for (auto& r : rows) r.avg /= static_cast<double>(recs_.size());
  std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.avg < b.avg; });
  std::vector<std::string> out;
  for (auto& r : rows) {
    if (r.low == 0 || out.size() >= n) continue;
    char buf[96]; std::snprintf(buf, sizeof buf, "%s (avg %.1f, %d low score%s)", r.name.c_str(), r.avg, r.low, r.low == 1 ? "" : "s");
    out.push_back(buf);
  }
  return out;
}
static std::string pad3(int n) { char b[16]; std::snprintf(b, sizeof b, "%03d", n); return b; }
std::string Progress::render_markdown(const std::string& start) const {
  std::ostringstream o;
  o << "# Engineering Training Progress\n\nStart date: " << start << "\nDifficulty: " << difficulty() << "/" << kMaxDifficulty << "\n\n## Scores\n\n"
    << "| Session | Date | Correctness | Clarity | Testing | Security | Exercise |\n|---|---|---|---|---|---|---|\n";
  for (auto& r : recs_)
    o << "| " << pad3(r.id) << " | " << r.date << " | " << r.s.correctness << " | " << r.s.clarity << " | " << r.s.testing << " | " << r.s.security << " | " << r.title << " |\n";
  o << "\n## Weakness tracker\n\n";
  auto w = weaknesses();
  if (w.empty()) o << "- none recorded yet\n"; else for (auto& x : w) o << "- " << x << "\n";
  if (needs_remedial()) o << "\n**Remedial practice required:** latest session scored 2 or below in a category.\n";
  return o.str();
}
static std::vector<std::string> cells(const std::string& line) {
  std::vector<std::string> c; std::string cur; bool started = false;
  for (char ch : line) {
    if (ch == '|') { if (started) { size_t a = cur.find_first_not_of(' '), b = cur.find_last_not_of(' '); c.push_back(a == std::string::npos ? "" : cur.substr(a, b - a + 1)); cur.clear(); } started = true; }
    else cur += ch;
  }
  return c;
}
Progress Progress::parse_markdown(const std::string& md, std::string* start) {
  Progress p; std::istringstream in(md);
  for (std::string line; std::getline(in, line);) {
    if (line.rfind("Start date:", 0) == 0 && start) { size_t a = line.find_first_not_of(' ', 11); *start = a == std::string::npos ? "" : line.substr(a); continue; }
    if (line.empty() || line[0] != '|') continue;
    auto c = cells(line);
    if (c.size() < 6 || c[0].empty() || !std::all_of(c[0].begin(), c[0].end(), [](unsigned char x) { return std::isdigit(x); })) continue;
    try {
      SessionRecord r; r.id = std::stoi(c[0]); r.date = c[1];
      r.s = {std::stoi(c[2]), std::stoi(c[3]), std::stoi(c[4]), std::stoi(c[5])};
      if (c.size() > 6) r.title = c[6];
      if (r.s.valid()) p.add(std::move(r));
    } catch (...) { /* pending/non-numeric rows are skipped */ }
  }
  return p;
}
std::string weekly_review(const Progress& p) {
  auto& rs = p.records();
  size_t from = rs.size() > 7 ? rs.size() - 7 : 0, n = rs.size() - from;
  std::ostringstream o; o << "# Weekly review\n\nSessions reviewed: " << n << "\n";
  if (n == 0) { o << "No graded sessions yet. Next focus: finish Exercise 001.\n"; return o.str(); }
  double a[4] = {0, 0, 0, 0};
  for (size_t i = from; i < rs.size(); ++i) { a[0] += rs[i].s.correctness; a[1] += rs[i].s.clarity; a[2] += rs[i].s.testing; a[3] += rs[i].s.security; }
  char b[160]; std::snprintf(b, sizeof b, "Averages: correctness %.1f, clarity %.1f, testing %.1f, security %.1f\n", a[0] / n, a[1] / n, a[2] / n, a[3] / n);
  o << b << "Difficulty: " << p.difficulty() << "/5\nTop weaknesses:\n";
  auto w = p.weaknesses(); if (w.empty()) o << "- none\n"; for (auto& x : w) o << "- " << x << "\n";
  o << (p.needs_remedial() ? "Next focus: targeted remedial practice on the lowest category.\n" : "Next focus: repeat the top weakness at current difficulty.\n");
  return o.str();
}
}  // namespace cma
