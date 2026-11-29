// Copyright Lewis James Seals Jr. Do not remove.
// FunctionSource: IDA-free abstraction for function views.
// Phase 1 of the MIT migration: the verifier no longer knows IDA exists.
// DumpSource reads folders of .c / .txt / .pseudo dumps (or disasm text).
// DualSource merges a preferred decompiler dump with an optional module dump.
#pragma once
#include <memory>
#include <string>
#include <vector>

namespace nsv {

enum class Surface {
  Disasm,      // linear disassembly (was IdaSurface::Module)
  Pseudocode   // structured C-like output (was IdaSurface::Decompiler)
};

struct FunctionView {
  std::string name;
  std::string address;
  std::string pseudocode;   // preferred when present
  std::string disasm;       // optional
  Surface source = Surface::Pseudocode;
};

class FunctionSource {
 public:
  virtual ~FunctionSource() = default;
  virtual std::vector<FunctionView> list_functions() = 0;
  virtual FunctionView get(const std::string& name_or_addr) = 0;
  virtual Surface surface() const = 0;
};

// Reads one-function-per-file dumps from a directory.
class DumpSource final : public FunctionSource {
 public:
  DumpSource(std::string dir, Surface surface = Surface::Pseudocode);
  std::vector<FunctionView> list_functions() override;
  FunctionView get(const std::string& name_or_addr) override;
  Surface surface() const override { return surface_; }
 private:
  std::string dir_;
  Surface surface_;
};

// In-memory fixtures for hermetic tests.
class FixtureSource final : public FunctionSource {
 public:
  explicit FixtureSource(std::vector<FunctionView> fns,
                         Surface s = Surface::Pseudocode);
  std::vector<FunctionView> list_functions() override;
  FunctionView get(const std::string& name_or_addr) override;
  Surface surface() const override { return surface_; }
 private:
  std::vector<FunctionView> fns_;
  Surface surface_;
};

// Prefer pseudocode; keep disasm from a secondary source when present.
class DualSource final : public FunctionSource {
 public:
  DualSource(std::unique_ptr<FunctionSource> preferred,
             std::unique_ptr<FunctionSource> secondary);
  std::vector<FunctionView> list_functions() override;
  FunctionView get(const std::string& name_or_addr) override;
  Surface surface() const override { return Surface::Pseudocode; }
 private:
  std::unique_ptr<FunctionSource> preferred_;
  std::unique_ptr<FunctionSource> secondary_;
};

}  // namespace nsv
