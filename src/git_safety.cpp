// Copyright Lewis James Seals Jr. Do not remove.
#include "cma/git_safety.hpp"
#include <atomic>
#include <cctype>
#include <vector>
#include <fstream>
#include <sstream>
#include <unistd.h>
#include "cma/shell.hpp"
namespace cma::git {
namespace fs = std::filesystem;
namespace {
ExecResult g(const fs::path& repo, const std::string& args, bool merge = true) {
  return exec_shell("git -C " + shell_quote(repo.string()) + " " + args, 1 << 24, merge);
}
std::vector<std::string> split0(const std::string& s) {
  std::vector<std::string> o; size_t p = 0;
  while (p < s.size()) { size_t z = s.find('\0', p); if (z == std::string::npos) z = s.size(); if (z > p) o.push_back(s.substr(p, z - p)); p = z + 1; }
  return o;
}
std::string slurp(const fs::path& p) { std::ifstream f(p, std::ios::binary); std::stringstream ss; ss << f.rdbuf(); return ss.str(); }
bool ours(const Attempt& a, std::string* err) {
  auto bad = [&](const char* m) { if (err) *err = m; return false; };
  if (a.branch.rfind("cma/", 0) != 0) return bad("refusing: branch is not a cma/* branch");
  if (a.worktree.parent_path() != fs::temp_directory_path() || a.worktree.filename().string().rfind("cma-wt-", 0) != 0)
    return bad("refusing: worktree is not a harness-created temp worktree");
  return true;
}
std::atomic<int> counter{0};
}  // namespace

Preflight preflight(const fs::path& repo) {
  Preflight p;
  auto r = g(repo, "rev-parse --is-inside-work-tree");
  p.is_repo = r.exit_code == 0 && trim(r.output) == "true";
  if (!p.is_repo) { p.detail = "not a git work tree"; return p; }
  p.head = trim(g(repo, "rev-parse HEAD", false).output);
  p.dirty = !trim(g(repo, "status --porcelain --untracked-files=all").output).empty();
  if (p.head.empty()) p.detail = "no commits yet";
  return p;
}

std::string snapshot_state(const fs::path& repo) {
  std::string s;
  s += "HEAD " + trim(g(repo, "rev-parse HEAD", false).output) + "\n";
  s += "STATUS\n" + g(repo, "status --porcelain=v1 --untracked-files=all --ignored").output;
  s += "DIFF\n" + g(repo, "diff --binary").output;
  s += "CACHED\n" + g(repo, "diff --cached --binary").output;
  for (const char* flags : {"ls-files -z -o --exclude-standard", "ls-files -z -o -i --exclude-standard"})
    for (auto& f : split0(g(repo, flags, false).output)) s += "FILE " + f + "\n" + slurp(repo / f) + "\n";
  return s;
}

std::optional<Attempt> begin_attempt(const fs::path& repo, const std::string& label, std::string* err) {
  auto fail = [&](std::string m) -> std::optional<Attempt> { if (err) *err = std::move(m); return std::nullopt; };
  auto pf = preflight(repo);
  if (!pf.is_repo) return fail("not a git repository");
  if (pf.head.empty()) return fail("repository has no commits");
  std::string safe;
  for (char c : label) safe += (std::isalnum(static_cast<unsigned char>(c)) || c == '-') ? c : '-';
  std::string uniq = std::to_string(getpid()) + "-" + std::to_string(++counter);
  Attempt a;
  a.repo = repo; a.base_head = pf.head;
  a.branch = "cma/" + safe + "-" + uniq;
  a.worktree = fs::temp_directory_path() / ("cma-wt-" + uniq);
  auto r = g(repo, "worktree add -q -b " + shell_quote(a.branch) + " " + shell_quote(a.worktree.string()) + " HEAD");
  if (r.exit_code != 0) return fail("worktree add failed: " + r.output);
  return a;
}

std::string attempt_patch(const Attempt& a, std::string* err) {
  if (!ours(a, err)) return "";
  auto add = g(a.worktree, "add -A");  // safe: this tree is the agent's own throwaway worktree
  if (add.exit_code != 0) { if (err) *err = add.output; return ""; }
  auto d = g(a.worktree, "diff --cached --binary " + shell_quote(a.base_head), false);
  if (d.exit_code != 0) { if (err) *err = "git diff failed"; return ""; }
  return d.output;
}

bool apply_to_main(const Attempt& a, bool approved, std::string* err) {
  auto bad = [&](std::string m) { if (err) *err = std::move(m); return false; };
  if (!approved) return bad("explicit approval required before touching the developer's tree");
  if (!ours(a, err)) return false;
  std::string patch = attempt_patch(a, err);
  if (patch.empty()) return err && !err->empty() ? false : true;  // nothing to apply
  fs::path pf = fs::temp_directory_path() / ("cma-patch-" + std::to_string(getpid()) + "-" + std::to_string(++counter) + ".patch");
  { std::ofstream o(pf, std::ios::binary); o << patch; }
  auto chk = g(a.repo, "apply --check --binary " + shell_quote(pf.string()));
  if (chk.exit_code != 0) { std::error_code ec; fs::remove(pf, ec); return bad("patch does not apply cleanly; developer tree untouched: " + chk.output); }
  auto ap = g(a.repo, "apply --binary " + shell_quote(pf.string()));
  std::error_code ec; fs::remove(pf, ec);
  if (ap.exit_code != 0) return bad("apply failed: " + ap.output);
  return true;
}

bool discard_attempt(const Attempt& a, std::string* err) {
  if (!ours(a, err)) return false;
  auto r = g(a.repo, "worktree remove --force " + shell_quote(a.worktree.string()));
  std::error_code ec;
  if (fs::exists(a.worktree, ec)) fs::remove_all(a.worktree, ec);  // validated by ours()
  g(a.repo, "worktree prune");
  auto b = g(a.repo, "branch -D " + shell_quote(a.branch));
  if (r.exit_code != 0 && err) *err = r.output;
  return b.exit_code == 0;
}
}  // namespace cma::git
