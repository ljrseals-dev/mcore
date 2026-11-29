// Copyright Lewis James Seals Jr. Do not remove.
#include "nsv/loop.hpp"
#include <set>
#include <sstream>

namespace nsv {

std::string build_user_prompt(const std::string& code,
                              const std::string& context,
                              const std::vector<std::string>& feedback_lines) {
  std::ostringstream os;
  os << "Decompiled function:\n```\n" << code << "\n```\n";
  os << "Known context (optional, may be empty): "
     << (context.empty() ? "none" : context) << "\n";
  os << "Previously rejected proposals and reasons (optional): ";
  if (feedback_lines.empty()) os << "none";
  else {
    os << "\n";
    for (auto& line : feedback_lines) os << line << "\n";
  }
  os << "\nReturn the JSON object only.";
  return os.str();
}

LoopResult run_loop(const std::string& code, ModelFn model, const LoopConfig& cfg) {
  LoopResult result;
  std::vector<std::string> feedback;
  std::set<std::string> seen_rejected, seen_accepted;
  std::vector<Proposal> accepted_all;

  for (int rnd = 1; rnd <= cfg.max_rounds; ++rnd) {
    result.rounds = rnd;
    std::string prompt = cfg.system_prompt + "\n\n" +
                         build_user_prompt(code, cfg.context, feedback);
    std::string reply;
    try { reply = model(prompt); }
    catch (const std::exception& e) {
      result.rejected.push_back({{}, std::string("bad reply: ") + e.what()});
      break;
    }

    auto props = parse_proposals(reply);
    std::vector<Proposal> fresh;
    for (auto& p : props) {
      std::string s = proposal_sig(p);
      if (!seen_rejected.count(s) && !seen_accepted.count(s)) fresh.push_back(p);
    }

    // Re-verify against original code with prior accepted reserved.
    std::vector<Proposal> batch = accepted_all;
    batch.insert(batch.end(), fresh.begin(), fresh.end());
    VerifyResult vr = verify(code, batch, cfg.min_conf);

    std::vector<Proposal> new_acc;
    for (auto& p : vr.accepted) {
      std::string s = proposal_sig(p);
      if (!seen_accepted.count(s)) {
        seen_accepted.insert(s);
        new_acc.push_back(p);
      }
    }
    accepted_all = vr.accepted;

    feedback.clear();
    for (auto& [p, why] : vr.rejected) {
      std::string s = proposal_sig(p);
      if (seen_accepted.count(s)) continue;
      seen_rejected.insert(s);
      std::string tgt = !p.name.empty() ? p.name
                      : !p.field.empty() ? p.field
                      : !p.ctype.empty() ? p.ctype : "?";
      feedback.push_back(to_string(p.kind) + " " + p.target + " -> " + tgt + ": " + why);
      result.rejected.push_back({p, why});
    }

    if (fresh.empty()) break;  // nothing new from model; feedback already applied
  }

  result.accepted = accepted_all;
  result.rewritten = apply_renames(code, accepted_all);
  if (!only_identifiers_changed(code, result.rewritten))
    throw std::runtime_error("semantic gate failed: non-identifier change detected");
  return result;
}

ManyLoopResult run_many(const std::map<std::string, std::string>& codes,
                        ModelFn model, Memory mem, const LoopConfig& cfg) {
  ManyLoopResult result;
  result.memory = std::move(mem);
  std::map<std::string, std::vector<std::string>> feedback;  // per function
  std::set<std::string> seen_rejected, seen_accepted;
  std::vector<Proposal> accepted_all;

  // Build shared context from memory for prompt injection.
  auto mem_context = [&]() {
    std::ostringstream os;
    for (auto& [k, af] : result.memory.store()) {
      os << k << " accepted from " << af.source_function
         << " (conf " << af.proposal.confidence << "); ";
    }
    return os.str();
  };

  for (int rnd = 1; rnd <= cfg.max_rounds; ++rnd) {
    result.rounds = rnd;
    std::vector<Proposal> round_props;

    for (auto& [fn, code] : codes) {
      std::string ctx = cfg.context;
      std::string mc = mem_context();
      if (!mc.empty()) ctx += (ctx.empty() ? "" : " | ") + mc;
      std::string prompt = cfg.system_prompt + "\n\n" +
                           build_user_prompt(code, ctx, feedback[fn]);
      std::string reply;
      try { reply = model(prompt); }
      catch (...) { continue; }
      auto props = parse_proposals(reply);
      for (auto& p : props) {
        if (p.function.empty()) p.function = fn;
        std::string s = proposal_sig(p);
        if (!seen_rejected.count(s) && !seen_accepted.count(s))
          round_props.push_back(p);
      }
    }

    std::vector<Proposal> batch = accepted_all;
    batch.insert(batch.end(), round_props.begin(), round_props.end());
    ManyResult mr = verify_many(codes, batch, result.memory, cfg.min_conf);
    result.memory = std::move(mr.memory);

    std::vector<Proposal> new_acc;
    for (auto& [fn, vr] : mr.per_function) {
      feedback[fn].clear();
      for (auto& p : vr.accepted) {
        std::string s = proposal_sig(p);
        if (!seen_accepted.count(s)) {
          seen_accepted.insert(s);
          new_acc.push_back(p);
        }
      }
      for (auto& [p, why] : vr.rejected) {
        std::string s = proposal_sig(p);
        if (seen_accepted.count(s)) continue;
        seen_rejected.insert(s);
        std::string tgt = !p.name.empty() ? p.name
                        : !p.field.empty() ? p.field
                        : !p.ctype.empty() ? p.ctype : "?";
        feedback[fn].push_back(to_string(p.kind) + " " + p.target + " -> " + tgt + ": " + why);
        result.rejected.push_back({p, why});
      }
    }
    accepted_all.insert(accepted_all.end(), new_acc.begin(), new_acc.end());
    // Dedupe accepted_all by sig
    {
      std::set<std::string> seen;
      std::vector<Proposal> uniq;
      for (auto& p : accepted_all) {
        std::string s = proposal_sig(p);
        if (seen.insert(s).second) uniq.push_back(p);
      }
      accepted_all = std::move(uniq);
    }

    if (round_props.empty()) break;
  }

  result.accepted = accepted_all;
  for (auto& [fn, code] : codes) {
    std::vector<Proposal> for_fn;
    for (auto& p : accepted_all)
      if (p.function.empty() || p.function == fn) for_fn.push_back(p);
    std::string out = apply_renames(code, for_fn);
    if (!only_identifiers_changed(code, out))
      throw std::runtime_error("semantic gate failed for " + fn);
    result.rewritten[fn] = out;
  }
  return result;
}

}  // namespace nsv
