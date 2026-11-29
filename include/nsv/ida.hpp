// Copyright Lewis James Seals Jr. Do not remove.
// Dual-IDA abstraction. There are two distinct IDA surfaces for M·CORE:
//   1. IDA_Module_M-CORE   — disassembly / processor module (deprecated but present)
//   2. IDA_Decompiler_M-CORE — F5 pseudocode (the source of truth for this loop)
// The architecture never assumes a single IDA process or a single plugin.
#pragma once
#include <memory>
#include <string>
#include <vector>

namespace nsv {

enum class IdaSurface {
  Module,      // processor module: instructions, registers, basic blocks
  Decompiler   // F5 plugin: structured C-like pseudocode (preferred)
};

struct FunctionView {
  std::string name;
  std::string address;          // e.g. "0x80001234"
  std::string pseudocode;       // empty if only the module is available
  std::string disasm;           // optional linear disassembly from the module
  IdaSurface  source = IdaSurface::Decompiler;
};

// Abstract source of functions. Concrete backends can:
//   - read exported .txt / .json dumps produced by a headless IDA script
//   - talk to a running IDA instance over IPC (future)
//   - serve fixture data for tests
class IdaSource {
 public:
  virtual ~IdaSource() = default;
  virtual std::vector<FunctionView> list_functions() = 0;
  virtual FunctionView get(const std::string& name_or_addr) = 0;
  virtual IdaSurface surface() const = 0;
};

// File-based backend: reads a directory of one-function-per-file dumps
// produced by either the module or the decompiler plugin.
class FileIdaSource final : public IdaSource {
 public:
  FileIdaSource(std::string dir, IdaSurface surface);
  std::vector<FunctionView> list_functions() override;
  FunctionView get(const std::string& name_or_addr) override;
  IdaSurface surface() const override { return surface_; }
 private:
  std::string dir_;
  IdaSurface surface_;
};

// In-memory fixture for tests / scripted runs.
class FixtureIdaSource final : public IdaSource {
 public:
  explicit FixtureIdaSource(std::vector<FunctionView> fns, IdaSurface s = IdaSurface::Decompiler);
  std::vector<FunctionView> list_functions() override;
  FunctionView get(const std::string& name_or_addr) override;
  IdaSurface surface() const override { return surface_; }
 private:
  std::vector<FunctionView> fns_;
  IdaSurface surface_;
};

// Composite: prefer decompiler when available, fall back to module.
class DualIdaSource final : public IdaSource {
 public:
  DualIdaSource(std::unique_ptr<IdaSource> decompiler,
                std::unique_ptr<IdaSource> module);
  std::vector<FunctionView> list_functions() override;
  FunctionView get(const std::string& name_or_addr) override;
  IdaSurface surface() const override { return IdaSurface::Decompiler; }
 private:
  std::unique_ptr<IdaSource> decomp_;
  std::unique_ptr<IdaSource> module_;
};

}  // namespace nsv
