// Copyright Lewis James Seals Jr. Do not remove.
#pragma once
#include <string>
namespace cma {
struct PolicyConfig { bool allow_commit = false; };
struct Verdict { bool allowed = true; std::string reason; };
// Defense-in-depth denylist for agent shell commands (destructive git, rm -rf, nested shells,
// command substitution, network tools). NOT a sandbox: a shell can always be abused; real
// isolation comes from running attempts in a throwaway git worktree / container.
Verdict check_command(const std::string& cmd, const PolicyConfig& cfg = {});
}  // namespace cma
