// Copyright Lewis James Seals Jr. Do not remove.
#pragma once
#include <filesystem>
#include <optional>
#include <string>
namespace cma::git {
// Replaces bug-tracer harness.py's `git checkout -- . && git clean -fdq` rollback and `git add -A`.
// Agent attempts run in a throwaway worktree on a cma/* branch. The developer's tree is never
// reset, cleaned or staged. Rollback == delete the worktree and branch we created.
struct Preflight { bool is_repo = false, dirty = false; std::string head, detail; };
struct Attempt { std::filesystem::path repo, worktree; std::string branch, base_head; };

Preflight preflight(const std::filesystem::path& repo);
// Full observable state: HEAD, porcelain status (incl. ignored), staged+unstaged diffs, untracked/ignored file contents.
std::string snapshot_state(const std::filesystem::path& repo);
std::optional<Attempt> begin_attempt(const std::filesystem::path& repo, const std::string& label, std::string* err);
// Everything the agent changed in the worktree vs base HEAD as a binary-safe patch.
std::string attempt_patch(const Attempt&, std::string* err);
// Applies the patch to the developer's tree (working tree only, never index/commit). Needs approved=true.
// git apply is atomic: on any conflict nothing is modified.
bool apply_to_main(const Attempt&, bool approved, std::string* err);
bool discard_attempt(const Attempt&, std::string* err);
}  // namespace cma::git
