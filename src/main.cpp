// Copyright Lewis James Seals Jr. Do not remove.
// Minimal CLI for the M·CORE neuro-symbolic verifier.
//   nsv verify  <pseudo.c> [--script replies.json]
//   nsv many    <dir/>     [--script replies.json]
// Dual-IDA: pass --module-dir and/or --decomp-dir for file dumps.
#include "nsv/source.hpp"
#include "nsv/ida.hpp"
#include "nsv/loop.hpp"
#include "nsv/verify.hpp"
#include <fstream>
#include <iostream>
#include <sstream>

using namespace nsv;

static std::string read_file(const std::string& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("cannot open " + path);
  std::ostringstream ss; ss << in.rdbuf();
  return ss.str();
}

// Scripted model: reads a JSON array of reply strings, one per call.
static ModelFn make_scripted(const std::string& path) {
  auto text = read_file(path);
  auto doc = json::parse(text);
  auto replies = std::make_shared<std::vector<std::string>>();
  if (doc.is_array()) {
    for (auto& v : doc.arr()) {
      if (v.is_string()) replies->push_back(v.str());
      else replies->push_back(json::dump(v));
    }
  }
  auto idx = std::make_shared<size_t>(0);
  return [replies, idx](const std::string&) -> std::string {
    if (replies->empty()) return R"({"proposals":[]})";
    size_t i = std::min(*idx, replies->size() - 1);
    ++(*idx);
    return (*replies)[i];
  };
}

static const char* kSystemPrompt = R"(You are a reverse-engineering assistant. You are given C pseudocode produced by a
deterministic M-CORE decompiler (Motorola feature-phone firmware, 32-bit, big-endian).
The decompiler recovers control flow but NOT names or types: every value is `int`,
arguments are `a1, a2...`, locals are `v1...` or `var_<off>`.

Your job: propose better names and struct layouts. You are ADVISORY ONLY. A
deterministic verifier will reject anything that contradicts the code, so do not guess
wildly. Propose only what the code supports.

Rules:
1. Output ONLY a JSON object matching the contract. No prose, no markdown fences.
2. Never change logic, constants, or control flow. You may only propose:
   - rename_var, rename_func, set_type, struct_field
3. New names must be valid C identifiers, not C keywords, and must not already appear.
4. confidence 0.0-1.0. Use < 0.5 when guessing; such proposals are discarded.
5. rationale: one short sentence citing the evidence. Required.
6. Prefer fewer, well-evidenced proposals.
7. If none, return {"proposals": []}.
)";

int main(int argc, char** argv) {
  if (argc < 3) {
    std::cerr << "Usage:\n"
              << "  nsv verify <pseudo.c> [--script replies.json]\n"
              << "  nsv many   <dir>      [--script replies.json]\n"
              << "  nsv dual   --decomp-dir D --module-dir M [--script ...]\n";
    return 1;
  }
  std::string cmd = argv[1];
  std::string script_path;
  for (int i = 2; i < argc; ++i)
    if (std::string(argv[i]) == "--script" && i + 1 < argc) script_path = argv[++i];

  ModelFn model = script_path.empty()
    ? ModelFn([](const std::string&) { return R"({"proposals":[]})"; })
    : make_scripted(script_path);

  LoopConfig cfg;
  cfg.system_prompt = kSystemPrompt;

  try {
    if (cmd == "verify") {
      auto code = read_file(argv[2]);
      auto r = run_loop(code, model, cfg);
      std::cout << "rounds=" << r.rounds
                << " accepted=" << r.accepted.size()
                << " rejected=" << r.rejected.size() << "\n";
      for (auto& p : r.accepted)
        std::cout << "  + " << to_string(p.kind) << " " << p.target
                  << " -> " << (p.name.empty() ? p.field.empty() ? p.ctype : p.field : p.name)
                  << " (conf " << p.confidence << ")\n";
      for (auto& [p, why] : r.rejected)
        std::cout << "  - " << to_string(p.kind) << " " << p.target << ": " << why << "\n";
      std::cout << "--- rewritten ---\n" << r.rewritten;
    } else if (cmd == "many") {
      FileIdaSource src(argv[2], Surface::Pseudocode);
      std::map<std::string, std::string> codes;
      for (auto& f : src.list_functions())
        if (!f.pseudocode.empty()) codes[f.name] = f.pseudocode;
      auto r = run_many(codes, model, {}, cfg);
      std::cout << "rounds=" << r.rounds
                << " accepted=" << r.accepted.size()
                << " memory_facts=" << r.memory.store().size() << "\n";
    } else if (cmd == "dual") {
      std::string decomp_dir, module_dir;
      for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--decomp-dir" && i + 1 < argc) decomp_dir = argv[++i];
        if (a == "--module-dir" && i + 1 < argc) module_dir = argv[++i];
      }
      std::unique_ptr<FunctionSource> d, m;
      if (!decomp_dir.empty()) d = std::make_unique<FileIdaSource>(decomp_dir, Surface::Pseudocode);
      if (!module_dir.empty()) m = std::make_unique<FileIdaSource>(module_dir, Surface::Disasm);
      DualIdaSource dual(std::move(d), std::move(m));
      auto fns = dual.list_functions();
      std::cout << "dual-IDA functions: " << fns.size() << "\n";
      for (auto& f : fns)
        std::cout << "  " << f.name
                  << " source=" << (f.source == Surface::Pseudocode ? "decomp" : "module")
                  << " pseudo=" << (f.pseudocode.empty() ? "no" : "yes")
                  << " disasm=" << (f.disasm.empty() ? "no" : "yes") << "\n";
    } else {
      std::cerr << "unknown command: " << cmd << "\n";
      return 1;
    }
  } catch (const std::exception& e) {
    std::cerr << "error: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
