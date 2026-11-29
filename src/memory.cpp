// Copyright Lewis James Seals Jr. Do not remove.
#include "nsv/memory.hpp"
#include "nsv/json.hpp"
#include <cmath>

namespace nsv {

void Memory::note_width(const std::string& symbol, int width) {
  auto& w = max_width_[symbol];
  if (width > w) w = width;
}

int Memory::max_width(const std::string& symbol) const {
  auto it = max_width_.find(symbol);
  return it == max_width_.end() ? 0 : it->second;
}

std::string Memory::key_for(const Proposal& p) {
  switch (p.kind) {
    case Kind::RenameFunc:
      return "rename_func:" + p.target;
    case Kind::StructField:
      return "struct:" + (p.struct_id.empty() ? p.target : p.struct_id) +
             ":" + std::to_string(p.offset);
    case Kind::SetType:
      // Only shared when the target is explicitly global (g: prefix) or struct-tagged.
      if (p.target.rfind("g:", 0) == 0 || !p.struct_id.empty())
        return "type:" + p.target;
      return "";  // local-only
    default:
      return "";  // local renames are not shared
  }
}

GateResult Memory::try_accept_shared(const Proposal& p, const std::string& fn,
                                     double evidence_bonus) {
  std::string key = key_for(p);
  if (key.empty()) return {true, "local-only"};  // not a shared fact

  // Global max-width hard gate for set_type.
  if (p.kind == Kind::SetType) {
    static const std::map<std::string, int> kCtypeSize = {
      {"char",1},{"u8",1},{"s8",1},{"short",2},{"u16",2},{"s16",2},
      {"int",4},{"u32",4},{"s32",4},{"ptr",4}
    };
    auto it = kCtypeSize.find(p.ctype);
    if (it == kCtypeSize.end()) return {false, "unknown ctype"};
    int need = max_width(p.target);
    if (need > 0 && it->second < need)
      return {false, "type size " + std::to_string(it->second) +
                     " < global max width " + std::to_string(need)};
  }

  double score = p.confidence + evidence_bonus;
  auto it = store_.find(key);
  if (it == store_.end()) {
    store_[key] = {p, fn, score};
    return {true, "ok"};
  }
  // Already have a fact. Near-tie with different value -> human review.
  const auto& prev = it->second;
  bool same_value = false;
  if (p.kind == Kind::RenameFunc) same_value = (p.name == prev.proposal.name);
  else if (p.kind == Kind::StructField)
    same_value = (p.field == prev.proposal.field && p.size == prev.proposal.size);
  else if (p.kind == Kind::SetType) same_value = (p.ctype == prev.proposal.ctype);

  if (same_value) return {true, "agrees with existing"};
  if (std::fabs(score - prev.score) < 0.05)
    return {false, "tie with existing fact from " + prev.source_function + "; human review"};
  if (score <= prev.score)
    return {false, "outvoted across functions by " + prev.source_function};
  // Stronger proposal overturns.
  store_[key] = {p, fn, score};
  return {true, "overrides weaker fact"};
}

const AcceptedFact* Memory::find(const std::string& key) const {
  auto it = store_.find(key);
  return it == store_.end() ? nullptr : &it->second;
}

std::string Memory::to_json() const {
  json::Object root;
  json::Object facts;
  for (auto& [k, af] : store_) {
    json::Object o;
    o["kind"] = to_string(af.proposal.kind);
    o["target"] = af.proposal.target;
    o["name"] = af.proposal.name;
    o["ctype"] = af.proposal.ctype;
    o["field"] = af.proposal.field;
    o["offset"] = af.proposal.offset;
    o["size"] = af.proposal.size;
    o["struct"] = af.proposal.struct_id;
    o["confidence"] = af.proposal.confidence;
    o["source"] = af.source_function;
    o["score"] = af.score;
    facts[k] = json::Value(std::move(o));
  }
  root["facts"] = json::Value(std::move(facts));
  json::Object widths;
  for (auto& [s, w] : max_width_) widths[s] = w;
  root["max_width"] = json::Value(std::move(widths));
  return json::dump(json::Value(std::move(root)));
}

Memory Memory::from_json(const std::string& text) {
  Memory m;
  json::Value doc = json::parse(text);
  if (!doc.is_object()) return m;
  if (auto* facts = doc.find("facts"); facts && facts->is_object()) {
    for (auto& [k, v] : facts->obj()) {
      if (!v.is_object()) continue;
      AcceptedFact af;
      af.proposal.kind = kind_from_string(v.str_or("kind"));
      af.proposal.target = v.str_or("target");
      af.proposal.name = v.str_or("name");
      af.proposal.ctype = v.str_or("ctype");
      af.proposal.field = v.str_or("field");
      af.proposal.offset = static_cast<int>(v.int_or("offset", -1));
      af.proposal.size = static_cast<int>(v.int_or("size", -1));
      af.proposal.struct_id = v.str_or("struct");
      af.proposal.confidence = v.num_or("confidence", 0.0);
      af.source_function = v.str_or("source");
      af.score = v.num_or("score", af.proposal.confidence);
      m.store_[k] = std::move(af);
    }
  }
  if (auto* w = doc.find("max_width"); w && w->is_object()) {
    for (auto& [s, v] : w->obj())
      if (v.is_number()) m.max_width_[s] = static_cast<int>(v.num());
  }
  return m;
}

}  // namespace nsv
