// Copyright Lewis James Seals Jr. Do not remove.
#include "cma/skills.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <set>
#include <sstream>
namespace cma {
namespace fs = std::filesystem;
static std::string lower(std::string s) { for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; }
static std::string strip(const std::string& s) {
  size_t a = s.find_first_not_of(" \t\r\n\"'"), b = s.find_last_not_of(" \t\r\n\"'");
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
bool parse_skill(const std::string& text, Skill& out) {
  std::istringstream in(text); std::string line;
  if (!std::getline(in, line) || strip(line) != "---") return false;
  bool closed = false;
  while (std::getline(in, line)) {
    if (strip(line) == "---") { closed = true; break; }
    auto c = line.find(':');
    if (c == std::string::npos || line[0] == ' ') continue;  // nested keys (metadata:) are ignored
    std::string k = strip(line.substr(0, c)), v = strip(line.substr(c + 1));
    if (k == "name") out.name = v; else if (k == "description") out.description = v; else if (k == "license") out.license = v;
  }
  if (!closed || out.name.empty() || out.description.empty()) return false;
  std::ostringstream body; body << in.rdbuf(); out.body = body.str();
  return true;
}
std::vector<Skill> load_skills(const fs::path& dir) {
  std::vector<Skill> v; std::error_code ec;
  if (!fs::is_directory(dir, ec)) return v;
  for (auto& e : fs::directory_iterator(dir, ec)) {
    fs::path f = e.path() / "SKILL.md";
    if (!fs::is_regular_file(f, ec)) continue;
    std::ifstream in(f, std::ios::binary); std::stringstream ss; ss << in.rdbuf();
    Skill s;
    if (parse_skill(ss.str(), s)) { s.path = f.string(); v.push_back(std::move(s)); }
  }
  std::sort(v.begin(), v.end(), [](const Skill& a, const Skill& b) { return a.name < b.name; });
  return v;
}
std::vector<const Skill*> select_skills(const std::vector<Skill>& all, const std::string& task, size_t k) {
  std::set<std::string> words; std::string w;
  for (char c : lower(task) + " ") { if (std::isalnum(static_cast<unsigned char>(c))) w += c; else { if (w.size() >= 4) words.insert(w); w.clear(); } }
  std::vector<std::pair<int, const Skill*>> scored;
  for (auto& s : all) {
    std::string hay = lower(s.name + " " + s.description);
    int score = 0;
    for (auto& x : words) if (hay.find(x) != std::string::npos) ++score;
    if (score > 0) scored.push_back({score, &s});
  }
  std::stable_sort(scored.begin(), scored.end(), [](auto& a, auto& b) { return a.first > b.first; });
  std::vector<const Skill*> r;
  for (size_t i = 0; i < scored.size() && i < k; ++i) r.push_back(scored[i].second);
  return r;
}
}  // namespace cma
