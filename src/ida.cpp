// Copyright Lewis James Seals Jr. Do not remove.
#include "nsv/ida.hpp"
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

namespace nsv {
namespace fs = std::filesystem;

// --- FileIdaSource ----------------------------------------------------------

FileIdaSource::FileIdaSource(std::string dir, IdaSurface surface)
  : dir_(std::move(dir)), surface_(surface) {}

std::vector<FunctionView> FileIdaSource::list_functions() {
  std::vector<FunctionView> out;
  std::error_code ec;
  for (auto& ent : fs::directory_iterator(dir_, ec)) {
    if (!ent.is_regular_file()) continue;
    auto path = ent.path();
    if (path.extension() != ".c" && path.extension() != ".txt" &&
        path.extension() != ".pseudo")
      continue;
    FunctionView fv;
    fv.name = path.stem().string();
    fv.source = surface_;
    std::ifstream in(path);
    std::ostringstream ss;
    ss << in.rdbuf();
    if (surface_ == IdaSurface::Decompiler) fv.pseudocode = ss.str();
    else fv.disasm = ss.str();
    out.push_back(std::move(fv));
  }
  return out;
}

FunctionView FileIdaSource::get(const std::string& name_or_addr) {
  for (auto& f : list_functions())
    if (f.name == name_or_addr || f.address == name_or_addr) return f;
  return {};
}

// --- FixtureIdaSource -------------------------------------------------------

FixtureIdaSource::FixtureIdaSource(std::vector<FunctionView> fns, IdaSurface s)
  : fns_(std::move(fns)), surface_(s) {}

std::vector<FunctionView> FixtureIdaSource::list_functions() { return fns_; }

FunctionView FixtureIdaSource::get(const std::string& name_or_addr) {
  for (auto& f : fns_)
    if (f.name == name_or_addr || f.address == name_or_addr) return f;
  return {};
}

// --- DualIdaSource ----------------------------------------------------------

DualIdaSource::DualIdaSource(std::unique_ptr<IdaSource> decompiler,
                             std::unique_ptr<IdaSource> module)
  : decomp_(std::move(decompiler)), module_(std::move(module)) {}

std::vector<FunctionView> DualIdaSource::list_functions() {
  // Prefer decompiler; merge names that only exist in the module.
  std::map<std::string, FunctionView> by_name;
  if (module_)
    for (auto& f : module_->list_functions()) by_name[f.name] = f;
  if (decomp_) {
    for (auto& f : decomp_->list_functions()) {
      auto& slot = by_name[f.name];
      if (slot.name.empty()) slot = f;
      else {
        // Keep module disasm, prefer decompiler pseudocode.
        slot.pseudocode = f.pseudocode;
        slot.source = IdaSurface::Decompiler;
      }
    }
  }
  std::vector<FunctionView> out;
  for (auto& [_, f] : by_name) out.push_back(f);
  return out;
}

FunctionView DualIdaSource::get(const std::string& name_or_addr) {
  FunctionView d, m;
  if (decomp_) d = decomp_->get(name_or_addr);
  if (module_) m = module_->get(name_or_addr);
  if (!d.name.empty()) {
    if (!m.disasm.empty()) d.disasm = m.disasm;
    return d;
  }
  return m;
}

}  // namespace nsv
