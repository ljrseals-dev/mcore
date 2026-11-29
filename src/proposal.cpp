// Copyright Lewis James Seals Jr. Do not remove.
#include "nsv/proposal.hpp"
#include <algorithm>
#include <regex>

namespace nsv {

Kind kind_from_string(const std::string& s) {
  if (s == "rename_var")   return Kind::RenameVar;
  if (s == "rename_func")  return Kind::RenameFunc;
  if (s == "set_type")     return Kind::SetType;
  if (s == "struct_field") return Kind::StructField;
  return Kind::Unknown;
}

std::string to_string(Kind k) {
  switch (k) {
    case Kind::RenameVar:   return "rename_var";
    case Kind::RenameFunc:  return "rename_func";
    case Kind::SetType:     return "set_type";
    case Kind::StructField: return "struct_field";
    default:                return "unknown";
  }
}

std::string proposal_sig(const Proposal& p) {
  // Stable, order-independent key for de-duplication.
  json::Object o;
  o["kind"]   = to_string(p.kind);
  o["target"] = p.target;
  json::Object v;
  if (!p.name.empty())      v["name"] = p.name;
  if (!p.ctype.empty())     v["ctype"] = p.ctype;
  if (!p.field.empty())     v["field"] = p.field;
  if (p.offset >= 0)        v["offset"] = p.offset;
  if (p.size >= 0)          v["size"] = p.size;
  if (p.argc >= 0)          v["argc"] = p.argc;
  if (!p.struct_id.empty()) v["struct"] = p.struct_id;
  o["value"] = json::Value(std::move(v));
  return json::dump(json::Value(std::move(o)));
}

std::vector<Proposal> parse_proposals(const std::string& model_text) {
  std::vector<Proposal> out;
  // Tolerate fences / prose: find the outermost { ... }
  std::string text = model_text;
  auto l = text.find('{');
  auto r = text.rfind('}');
  if (l == std::string::npos || r == std::string::npos || r <= l) return out;
  text = text.substr(l, r - l + 1);

  json::Value doc;
  try { doc = json::parse(text); }
  catch (...) { return out; }
  if (!doc.is_object()) return out;
  auto* props = doc.find("proposals");
  if (!props || !props->is_array()) return out;

  std::string fn = doc.str_or("function");

  for (auto& item : props->arr()) {
    if (!item.is_object()) continue;
    Proposal p;
    p.kind = kind_from_string(item.str_or("kind"));
    if (p.kind == Kind::Unknown) continue;
    p.target = item.str_or("target");
    if (p.target.empty()) continue;
    p.confidence = item.num_or("confidence", 0.0);
    p.rationale  = item.str_or("rationale");
    p.function   = item.str_or("function", fn);

    auto* val = item.find("value");
    if (!val || !val->is_object()) continue;
    p.name      = val->str_or("name");
    p.ctype     = val->str_or("ctype");
    p.field     = val->str_or("field");
    p.struct_id = val->str_or("struct");
    p.offset    = static_cast<int>(val->int_or("offset", -1));
    p.size      = static_cast<int>(val->int_or("size", -1));
    p.argc      = static_cast<int>(val->int_or("argc", -1));
    out.push_back(std::move(p));
  }
  return out;
}

}  // namespace nsv
