// Copyright Lewis James Seals Jr. Do not remove.
#include "cma/constraints.hpp"
#include <regex>
#include <cctype>
#include <sstream>
namespace cma {
std::vector<std::string> check_patch_constraints(const std::string& diff, const PatchCheckOptions& o) {
  static const std::regex heap(R"(\b(new\s|malloc\s*\(|calloc\s*\(|realloc\s*\(|std::vector|std::string|make_unique|make_shared))");
  static const std::regex simd(R"((immintrin|arm_neon|_mm256_|vld1q_))");
  static const std::regex stub(R"((TODO|FIXME|not implemented|unimplemented|placeholder|\bstub\b))", std::regex::icase);
  std::vector<std::string> v;
  bool heap_hit = false, simd_hit = false, stub_hit = false, copyright_removed = false, guarded = false;
  std::istringstream in(diff);
  for (std::string line; std::getline(in, line);) {
    if (line.rfind("+++", 0) == 0 || line.rfind("---", 0) == 0) continue;
    if (!line.empty() && line[0] == '+') {
      if (std::regex_search(line, heap)) heap_hit = true;
      if (std::regex_search(line, simd)) simd_hit = true;
      if (std::regex_search(line, stub)) stub_hit = true;
      if (line.find("#ifdef") != std::string::npos || line.find("#if ") != std::string::npos) guarded = true;
    } else if (!line.empty() && line[0] == '-' && line.find("Copyright Lewis James Seals") != std::string::npos) {
      copyright_removed = true;
    } else if (line.find("#ifdef") != std::string::npos || line.find("#if ") != std::string::npos) guarded = true;
  }
  if (o.crypto_core && heap_hit) v.push_back("new heap allocation in diff");
  if (simd_hit && !guarded) v.push_back("SIMD without #ifdef guard");
  if (copyright_removed) v.push_back("copyright removed");
  if (o.forbid_stubs && stub_hit) v.push_back("stub/placeholder marker added");
  return v;
}

std::optional<RoundReport> parse_round_report(const std::string& text) {
  static const char* keys[4] = {"VULN:", "CAUSE:", "FIX:", "TEST:"};
  std::string parts[4]; int cur = -1; std::istringstream in(text);
  for (std::string line; std::getline(in, line);) {
    bool header = false;
    for (int k = 0; k < 4; ++k) {
      std::string key = keys[k];
      if (line.rfind(key, 0) == 0) {
        if (k != cur + 1) return std::nullopt;  // out of order, duplicated, or skipped
        cur = k; header = true;
        parts[k] = line.substr(key.size());
        break;
      }
    }
    if (header) continue;
    if (cur < 0) { if (line.find_first_not_of(" \t\r") != std::string::npos) return std::nullopt; continue; }
    parts[cur] += "\n" + line;
  }
  if (cur != 3) return std::nullopt;
  auto t = [](std::string s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
  };
  return RoundReport{t(parts[0]), t(parts[1]), t(parts[2]), t(parts[3])};
}
}  // namespace cma
