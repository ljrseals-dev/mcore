// Copyright Lewis James Seals Jr. Do not remove.
#pragma once
#include <string>
namespace cma {
std::string shell_quote(const std::string& s);
struct ExecResult { int exit_code = -1; std::string output; bool truncated = false; };
// Runs a shell line via popen. merge_stderr appends 2>&1. POSIX only.
ExecResult exec_shell(const std::string& line, size_t max_output, bool merge_stderr = true);
std::string trim(std::string s);
}  // namespace cma
