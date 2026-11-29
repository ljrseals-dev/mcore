// Copyright Lewis James Seals Jr. Do not remove.
#pragma once
#include <set>
#include <string>
#include "cma/command_policy.hpp"
#include "cma/json.hpp"
#include "cma/sandbox.hpp"
namespace cma {
struct ToolResult { bool ok = false; std::string output; int exit_code = 0; };
struct ToolConfig {
  size_t max_read_bytes = 1 << 20;
  size_t max_write_bytes = 2 << 20;
  size_t max_output = 64 << 10;
  int cmd_timeout_s = 120;
  bool require_read_before_write = true;  // bug-tracer rule: read before modify
  PolicyConfig policy;
};
// The tool contract from bug-tracer's MASTER_PROMPT: run_command, read_file, write_file, list_dir.
class ToolBox {
 public:
  ToolBox(Sandbox sb, ToolConfig cfg = {}) : sb_(std::move(sb)), cfg_(std::move(cfg)) {}
  ToolResult read_file(const std::string& path, long start_line = 1, long end_line = 0);
  ToolResult write_file(const std::string& path, const std::string& content);
  ToolResult list_dir(const std::string& path);
  ToolResult run_command(const std::string& cmd);
  ToolResult dispatch(const std::string& name, const json::Value& args);
  static json::Value schema();
  const Sandbox& sandbox() const { return sb_; }
 private:
  Sandbox sb_;
  ToolConfig cfg_;
  std::set<std::string> read_;
};
}  // namespace cma
