// Copyright Lewis James Seals Jr. Do not remove.
#include "nsv/facts.hpp"
#include <cctype>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <vector>

namespace nsv {
namespace {

const std::set<std::string> kCKeywords = {
  "int","char","short","long","if","else","for","while","return","void",
  "struct","union","enum","static","const","signed","unsigned","switch",
  "case","break","default","do","goto","sizeof","typedef","volatile"
};

const std::map<std::string, int> kWidthOf = {
  {"char",1}, {"unsigned char",1},
  {"short",2}, {"unsigned short",2},
  {"int",4}, {"unsigned int",4}, {"unsigned",4}, {"long",4}
};

std::string trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(s[b-1]))) --b;
  return s.substr(a, b - a);
}

std::vector<std::string> split_csv(const std::string& s) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : s) {
    if (c == ',') { if (!trim(cur).empty()) out.push_back(trim(cur)); cur.clear(); }
    else cur += c;
  }
  if (!trim(cur).empty()) out.push_back(trim(cur));
  return out;
}

// Count top-level arguments given the index of the opening '('.
int count_args(const std::string& s, size_t open_paren) {
  int depth = 0, commas = 0;
  bool empty = true;
  for (size_t i = open_paren; i < s.size(); ++i) {
    char c = s[i];
    if (c == '(') { ++depth; continue; }
    if (c == ')') {
      if (--depth == 0) return empty ? 0 : commas + 1;
      continue;
    }
    if (depth == 1 && c == ',') { ++commas; empty = true; }
    else if (depth == 1 && !std::isspace(static_cast<unsigned char>(c))) empty = false;
  }
  return empty ? 0 : commas + 1;
}

}  // namespace

Facts parse_pseudocode(const std::string& text) {
  Facts f;
  static const std::regex FUNC_RE(R"(^\s*(?:\w+\s+)+?(\w+)\s*\(([^)]*)\)\s*\{?\s*$)");
  static const std::regex LOCAL_RE(R"(^\s*(?:int|unsigned int|char|short)\s+((?:\w+\s*,?\s*)+);)");
  static const std::regex DEREF_RE(
    R"(\*\(\s*((?:unsigned\s+)?\w+)\s*\*\s*\)\s*\(?\s*(\w+)\s*(?:\+\s*(0x[0-9a-fA-F]+|\d+))?\s*\)?)");
  // Name only; nested-arg counting done manually so *(int*)(a1+28) works.
  static const std::regex CALL_RE(R"(\b([A-Za-z_]\w*)\s*\()");
  static const std::regex IDENT_RE(R"(\b[A-Za-z_]\w*\b)");

  std::istringstream iss(text);
  std::string ln;
  while (std::getline(iss, ln)) {
    std::smatch m;
    if (f.name.empty() && std::regex_match(ln, m, FUNC_RE)) {
      std::string head = trim(ln);
      if (head.rfind("if", 0) == 0 || head.rfind("while", 0) == 0 || head.rfind("return", 0) == 0)
        ; // skip
      else {
        f.name = m[1].str();
        for (auto& a : split_csv(m[2].str())) {
          std::istringstream ps(a);
          std::string tok, last;
          while (ps >> tok) last = tok;
          if (!last.empty()) f.args.push_back(last);
        }
        continue;
      }
    }
    if (std::regex_match(ln, m, LOCAL_RE)) {
      for (auto& x : split_csv(m[1].str()))
        if (!x.empty()) f.locals.push_back(x);
      continue;
    }
    for (std::sregex_iterator it(ln.begin(), ln.end(), DEREF_RE), end; it != end; ++it) {
      auto& sm = *it;
      std::string ty = sm[1].str();
      std::string base = sm[2].str();
      int off = 0;
      if (sm[3].matched) off = static_cast<int>(std::stoul(sm[3].str(), nullptr, 0));
      int w = 4;
      auto wit = kWidthOf.find(ty);
      if (wit != kWidthOf.end()) w = wit->second;
      f.derefs.push_back({base, off, w});
    }
    for (std::sregex_iterator it(ln.begin(), ln.end(), CALL_RE), end; it != end; ++it) {
      auto& sm = *it;
      std::string nm = sm[1].str();
      if (kCKeywords.count(nm) || nm == f.name) continue;
      size_t open = static_cast<size_t>(sm.position(0) + sm.length(0) - 1); // '('
      int argc = count_args(ln, open);
      f.calls.push_back({nm, argc});
    }
    for (std::sregex_iterator it(ln.begin(), ln.end(), IDENT_RE), end; it != end; ++it)
      f.idents.insert(it->str());
  }
  return f;
}

}  // namespace nsv
