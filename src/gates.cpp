// Copyright Lewis James Seals Jr. Do not remove.
#include "nsv/gates.hpp"
#include <regex>
#include <set>

namespace nsv {
namespace {

const std::map<std::string, int> kCtypeSize = {
  {"char",1},{"u8",1},{"s8",1},
  {"short",2},{"u16",2},{"s16",2},
  {"int",4},{"u32",4},{"s32",4},{"ptr",4}
};

const std::set<std::string> kCKeywords = {
  "int","char","short","long","if","else","for","while","return","void",
  "struct","union","enum","static","const","signed","unsigned","switch",
  "case","break","default","do","goto","sizeof","typedef","volatile"
};

bool is_ident(const std::string& n) {
  if (n.empty() || std::isdigit(static_cast<unsigned char>(n[0]))) return false;
  for (char c : n)
    if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_')) return false;
  return true;
}

}  // namespace

GateResult check_local(const Facts& f, const Proposal& p,
                       const std::map<std::string, std::string>& taken) {
  std::set<std::string> known(f.args.begin(), f.args.end());
  known.insert(f.locals.begin(), f.locals.end());

  switch (p.kind) {
    case Kind::RenameVar: {
      if (!known.count(p.target)) return {false, "unknown variable " + p.target};
      if (!is_ident(p.name)) return {false, "bad identifier"};
      if (kCKeywords.count(p.name)) return {false, "C keyword"};
      if (f.idents.count(p.name) || taken.count(p.name)) return {false, "name collision"};
      return {true, "ok"};
    }
    case Kind::SetType: {
      auto it = kCtypeSize.find(p.ctype);
      if (it == kCtypeSize.end()) return {false, "unknown ctype"};
      int max_w = 0;
      for (auto& d : f.derefs)
        if (d.base == p.target && d.offset == 0 && d.width > max_w) max_w = d.width;
      if (max_w > 0 && it->second < max_w)
        return {false, "type size " + std::to_string(it->second) +
                       " < access width " + std::to_string(max_w)};
      return {true, "ok"};
    }
    case Kind::StructField: {
      std::map<int, int> seen;
      for (auto& d : f.derefs)
        if (d.base == p.target) seen[d.offset] = d.width;
      if (!seen.count(p.offset)) return {false, "offset never accessed"};
      if (seen[p.offset] != p.size)
        return {false, "size " + std::to_string(p.size) +
                       " != observed " + std::to_string(seen[p.offset])};
      return {true, "ok"};
    }
    case Kind::RenameFunc: {
      const Call* hit = nullptr;
      for (auto& c : f.calls) if (c.name == p.target) { hit = &c; break; }
      if (!hit) return {false, p.target + " not called here"};
      if (!is_ident(p.name) || kCKeywords.count(p.name)) return {false, "bad function name"};
      if (p.argc >= 0 && p.argc != hit->argc)
        return {false, "argc " + std::to_string(p.argc) +
                       " != observed " + std::to_string(hit->argc)};
      return {true, "ok"};
    }
    default:
      return {false, "unknown kind"};
  }
}

std::string apply_renames(const std::string& pseudocode,
                          const std::vector<Proposal>& accepted) {
  std::string out = pseudocode;
  for (auto& p : accepted) {
    if (p.kind != Kind::RenameVar && p.kind != Kind::RenameFunc) continue;
    if (p.name.empty()) continue;
    // Whole-word only.
    std::regex re("\\b" + std::regex_replace(p.target, std::regex("[.^$|()\\[\\]{}*+?\\\\]"), "\\$&") + "\\b");
    out = std::regex_replace(out, re, p.name);
  }
  return out;
}

bool only_identifiers_changed(const std::string& before, const std::string& after) {
  static const std::regex IDENT_RE(R"(\b[A-Za-z_]\w*\b)");
  auto skeleton = [](const std::string& s) {
    return std::regex_replace(s, IDENT_RE, "ID");
  };
  return skeleton(before) == skeleton(after);
}

}  // namespace nsv
