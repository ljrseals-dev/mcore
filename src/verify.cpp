// Copyright Lewis James Seals Jr. Do not remove.
#include "nsv/verify.hpp"
#include <algorithm>
#include <map>
#include <set>

namespace nsv {
namespace {

// Shared proposal kinds that go through Memory.
bool is_shared_kind(Kind k) {
  return k == Kind::RenameFunc || k == Kind::StructField || k == Kind::SetType;
}

// Evidence bonus: +0.2 when a set_type exactly matches an observed width
// in the proposing function, or when a struct_field matches an exact deref.
double evidence_bonus_for(const Facts& f, const Proposal& p) {
  if (p.kind == Kind::SetType) {
    static const std::map<std::string, int> kCtypeSize = {
      {"char",1},{"u8",1},{"s8",1},{"short",2},{"u16",2},{"s16",2},
      {"int",4},{"u32",4},{"s32",4},{"ptr",4}
    };
    auto it = kCtypeSize.find(p.ctype);
    if (it == kCtypeSize.end()) return 0.0;
    for (auto& d : f.derefs)
      if (d.base == p.target && d.offset == 0 && d.width == it->second)
        return 0.2;
  }
  if (p.kind == Kind::StructField) {
    for (auto& d : f.derefs)
      if (d.base == p.target && d.offset == p.offset && d.width == p.size)
        return 0.2;
  }
  return 0.0;
}

}  // namespace

VerifyResult verify(const std::string& pseudocode,
                    const std::vector<Proposal>& proposals,
                    double min_conf) {
  VerifyResult r;
  r.facts = parse_pseudocode(pseudocode);
  std::map<std::string, std::string> taken;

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

  // Parse all functions once.
  std::map<std::string, Facts> facts_by_fn;
  for (auto& [fn, code] : codes)
    facts_by_fn[fn] = parse_pseudocode(code);

  // Pass 0: global max-width only for explicit g: symbols (and struct-tagged).
  // Local symbols never share a width bucket across functions.
  for (auto& [fn, facts] : facts_by_fn) {
    for (auto& d : facts.derefs) {
      if (d.base.rfind("g:", 0) == 0)
        out.memory.note_width(d.base, d.width);
    }
  }

  // Group proposals: only proposals with an explicit function tag are applied.
  // Untagged proposals are rejected (not broadcast).
  std::map<std::string, std::vector<Proposal>> by_fn;
  std::vector<std::pair<Proposal, std::string>> untagged_rejected;
  for (auto& p : proposals) {
    if (p.function.empty()) {
      untagged_rejected.push_back({p, "untagged proposal requires function field"});
      continue;
    }
    by_fn[p.function].push_back(p);
  }

  // Pass 1: local gates only. Collect candidates; do not commit shared facts yet.
  struct Candidate {
    Proposal p;
    std::string fn;
    double bonus = 0.0;
  };
  std::vector<Candidate> shared_candidates;
  std::map<std::string, VerifyResult> local_results;

  for (auto& [fn, code] : codes) {
    auto& facts = facts_by_fn[fn];
    std::vector<Proposal> local_props = by_fn[fn];  // no untagged broadcast

    VerifyResult vr;
    vr.facts = facts;
    std::map<std::string, std::string> taken;

    std::vector<Proposal> sorted = local_props;
    std::sort(sorted.begin(), sorted.end(),
              [](const Proposal& a, const Proposal& b) {
                return a.confidence > b.confidence;
              });

    for (auto& p : sorted) {
      if (p.confidence < min_conf) {
        vr.rejected.push_back({p, "low confidence"});
        continue;
      }
      GateResult g = check_local(facts, p, taken);
      if (!g.ok) {
        vr.rejected.push_back({p, g.reason});
        continue;
      }
      // Local-only (rename_var, and set_type without g:/struct) accepted now.
      // Shared kinds go to the global candidate pool.
      if (is_shared_kind(p.kind) &&
          (p.kind == Kind::RenameFunc ||
           p.kind == Kind::StructField ||
           p.target.rfind("g:", 0) == 0 ||
           !p.struct_id.empty())) {
        double bonus = evidence_bonus_for(facts, p);
        shared_candidates.push_back({p, fn, bonus});
      } else {
        vr.accepted.push_back(p);
        if (p.kind == Kind::RenameVar || p.kind == Kind::RenameFunc)
          taken[p.name] = p.target;
      }
    }
    local_results[fn] = std::move(vr);
  }

  // Pass 2: resolve all shared candidates by confidence+bonus (order-independent).
  std::sort(shared_candidates.begin(), shared_candidates.end(),
            [](const Candidate& a, const Candidate& b) {
              return (a.p.confidence + a.bonus) > (b.p.confidence + b.bonus);
            });

  std::map<std::string, std::vector<Proposal>> shared_accepted_by_fn;
  std::map<std::string, std::vector<std::pair<Proposal, std::string>>> shared_rejected_by_fn;

  for (auto& c : shared_candidates) {
    GateResult g = out.memory.try_accept_shared(c.p, c.fn, c.bonus);
    if (g.ok) {
      // Only keep if this proposal is still the winner in the store.
      // try_accept_shared already updated the store; confirm our value won.
      shared_accepted_by_fn[c.fn].push_back(c.p);
    } else {
      shared_rejected_by_fn[c.fn].push_back({c.p, g.reason});
    }
  }

  // Pass 3: reconcile per-function results with final Memory winners.
  // Drop any accepted shared proposal that is no longer the stored winner.
  for (auto& [fn, vr] : local_results) {
    // Add shared accepts that survived.
    for (auto& p : shared_accepted_by_fn[fn]) {
      // Verify this is still the store winner for its key.
      // (A later higher-scoring candidate may have overridden.)
      // We re-check via a soft presence test: if Memory has a different value, drop.
      bool still_winner = true;
      if (p.kind == Kind::RenameFunc) {
        auto* fact = out.memory.find("rename_func:" + p.target);
        if (fact && fact->proposal.name != p.name) still_winner = false;
      } else if (p.kind == Kind::StructField) {
        std::string sid = p.struct_id.empty() ? p.target : p.struct_id;
        auto* fact = out.memory.find("struct:" + sid + ":" + std::to_string(p.offset));
        if (fact && (fact->proposal.field != p.field || fact->proposal.size != p.size))
          still_winner = false;
      } else if (p.kind == Kind::SetType) {
        auto* fact = out.memory.find("type:" + p.target);
        if (fact && fact->proposal.ctype != p.ctype) still_winner = false;
      }
      if (still_winner) vr.accepted.push_back(p);
      else vr.rejected.push_back({p, "outvoted across functions"});
    }
    for (auto& pr : shared_rejected_by_fn[fn])
      vr.rejected.push_back(pr);
    // Attach untagged rejections only once (to the first function) so they surface.
  }
  // Surface untagged rejections on an empty key entry if needed.
  if (!untagged_rejected.empty()) {
    // Attach to a synthetic result so callers can see them.
    // Prefer attaching to every function's rejected list is wrong; attach once
    // under a special key.
    VerifyResult untagged_vr;
    untagged_vr.rejected = untagged_rejected;
    // Put under "" so it is visible without polluting real functions.
    out.per_function[""] = std::move(untagged_vr);
  }

  out.per_function.insert(local_results.begin(), local_results.end());
  return out;
}

}  // namespace nsv
