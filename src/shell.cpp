// Copyright Lewis James Seals Jr. Do not remove.
#include "cma/shell.hpp"
#include <algorithm>
#include <cstdio>
#include <sys/wait.h>
namespace cma {
std::string shell_quote(const std::string& s) {
  std::string o = "'";
  for (char c : s) { if (c == '\'') o += "'\\''"; else o += c; }
  return o + "'";
}
ExecResult exec_shell(const std::string& line, size_t max_output, bool merge_stderr) {
  ExecResult r;
  std::string full = merge_stderr ? line + " 2>&1" : line;
  FILE* p = popen(full.c_str(), "r");
  if (!p) { r.output = "popen failed"; return r; }
  char buf[4096];
  size_t n;
  while ((n = fread(buf, 1, sizeof buf, p)) > 0) {
    if (r.output.size() < max_output) r.output.append(buf, std::min(n, max_output - r.output.size()));
    else r.truncated = true;  // keep draining so the child never blocks
  }
  int st = pclose(p);
  if (WIFEXITED(st)) r.exit_code = WEXITSTATUS(st);
  else if (WIFSIGNALED(st)) r.exit_code = 128 + WTERMSIG(st);
  return r;
}
std::string trim(std::string s) {
  while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
  size_t i = 0;
  while (i < s.size() && (s[i] == ' ' || s[i] == '\n')) ++i;
  return s.substr(i);
}
}  // namespace cma
