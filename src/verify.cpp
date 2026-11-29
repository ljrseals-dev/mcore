// Copyright Lewis James Seals Jr. Do not remove.
#include "nsv/verify.hpp"
#include <algorithm>

namespace nsv {

VerifyResult verify(const std::string& pseudocode,
                    const std::vector<Proposal>& proposals,
                    double min_conf) {
  VerifyResult r;
  r.facts = parse_pseudocode(pseudocode);
  std::map<std::string, std::string> taken;  // new_name -> old target

  // Highest confidence first (order-independent contested names).
  std::vector<Proposal> sorted = proposals;
  std::sort(sorted.begin(), sorted.end(),
            [](const Proposal& a, const Proposal& b) {
              return a.confidence > b.confidence;
            });

  for (auto& p : sorted) {
    if (p.confidence < min_conf) {
      r.rejected.push_back({p, "low confidence"});
      continue;
    }
    GateResult g = check_local(r.facts, p, taken);
    if (g.ok) {
      r.accepted.push_back(p);
      if (p.kind == Kind::RenameVar || p.kind == Kind::RenameFunc)
        taken[p.name] = p.target;
    } else {
      r.rejected.push_back({p, g.reason});
    }
  }
  return r;
}

ManyResult verify_many(const std::map<std::string, std::string>& codes,
                       const std::vector<Proposal>& proposals,
                       Memory mem,
                       double min_conf) {
  ManyResult out;
  out.memory = std::move(mem);

  // Pass 0: collect max widths for any g: symbols from all functions.
  for (auto& [fn, code] : codes) {
    Facts f = parse_pseudocode(code);
    for (auto& d : f.derefs) {
      // Record width under the base name; globals may be tagged later.
      out.memory.note_width(d.base, d.width);
      if (d.base.rfind("g:", 0) == 0)
        out.memory.note_width(d.base, d.width);
    }
  }

  // Group proposals by function (or untagged).
  std::map<std::string, std::vector<Proposal>> by_fn;
  for (auto& p : proposals) {
    std::string key = p.function.empty() ? "" : p.function;
    by_fn[key].push_back(p);
  }

  // Pass 1: local gates per function.
  for (auto& [fn, code] : codes) {
    std::vector<Proposal> local = by_fn[fn];
    // Also include untagged proposals that target symbols in this function.
    for (auto& p : by_fn[""]) local.push_back(p);

    VerifyResult vr = verify(code, local, min_conf);

    // Pass 2: shared-memory gate on the locally accepted set.
    std::vector<Proposal> still_accepted;
    for (auto& p : vr.accepted) {
      GateResult g = out.memory.try_accept_shared(p, fn);
      if (g.ok) still_accepted.push_back(p);
      else vr.rejected.push_back({p, g.reason});
    }
    vr.accepted = std::move(still_accepted);
    out.per_function[fn] = std::move(vr);
  }
  return out;
}

}  // namespace nsv
