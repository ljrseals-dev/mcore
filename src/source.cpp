// Copyright Lewis James Seals Jr. Do not remove.
#include "nsv/source.hpp"
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

namespace nsv {
namespace fs = std::filesystem;

DumpSource::DumpSource(std::string dir, Surface surface)
  : dir_(std::move(dir)), surface_(surface) {}

std::vector<FunctionView> DumpSource::list_functions() {
  std::vector<FunctionView> out;
  std::error_code ec;
  for (auto& ent : fs::directory_iterator(dir_, ec)) {
    if (!ent.is_regular_file()) continue;
    auto path = ent.path();
    auto ext = path.extension().string();
    if (ext != ".c" && ext != ".txt" && ext != ".pseudo" && ext != ".asm")
      continue;
    FunctionView fv;
    fv.name = path.stem().string();
    fv.source = surface_;
    std::ifstream in(path);
    std::ostringstream ss;
    ss << in.rdbuf();
    if (surface_ == Surface::Pseudocode) fv.pseudocode = ss.str();
    else fv.disasm = ss.str();
    out.push_back(std::move(fv));
  }
  return out;
}

FunctionView DumpSource::get(const std::string& name_or_addr) {
  for (auto& f : list_functions())
    if (f.name == name_or_addr || f.address == name_or_addr) return f;
  return {};
}

FixtureSource::FixtureSource(std::vector<FunctionView> fns, Surface s)
  : fns_(std::move(fns)), surface_(s) {}

std::vector<FunctionView> FixtureSource::list_functions() { return fns_; }

FunctionView FixtureSource::get(const std::string& name_or_addr) {
  for (auto& f : fns_)
    if (f.name == name_or_addr || f.address == name_or_addr) return f;
  return {};
}

DualSource::DualSource(std::unique_ptr<FunctionSource> preferred,
                       std::unique_ptr<FunctionSource> secondary)
  : preferred_(std::move(preferred)), secondary_(std::move(secondary)) {}

std::vector<FunctionView> DualSource::list_functions() {
  std::map<std::string, FunctionView> by_name;
  if (secondary_)
    for (auto& f : secondary_->list_functions()) by_name[f.name] = f;
  if (preferred_) {
    for (auto& f : preferred_->list_functions()) {
      auto& slot = by_name[f.name];
      if (slot.name.empty()) slot = f;
      else {
        if (!f.pseudocode.empty()) slot.pseudocode = f.pseudocode;
        if (!f.disasm.empty() && slot.disasm.empty()) slot.disasm = f.disasm;
        slot.source = Surface::Pseudocode;
      }
    }
  }
  std::vector<FunctionView> out;
  for (auto& [_, f] : by_name) out.push_back(f);
  return out;
}

FunctionView DualSource::get(const std::string& name_or_addr) {
  FunctionView p, s;
  if (preferred_) p = preferred_->get(name_or_addr);
  if (secondary_) s = secondary_->get(name_or_addr);
  if (!p.name.empty()) {
    if (p.disasm.empty() && !s.disasm.empty()) p.disasm = s.disasm;
    return p;
  }
  return s;
}

}  // namespace nsv
