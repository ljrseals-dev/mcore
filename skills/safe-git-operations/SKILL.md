---
name: safe-git-operations
description: Protects developer work: branch-first changes, isolated worktrees, no destructive cleanup, no force push, no blanket git add, no silent commits, approval before touching the developer tree.
license: LicenseRef-Proprietary
metadata:
  author: Lewis James Seals Jr.
  origin: original (references DemoLab concepts; no upstream text copied)
  version: "1.0.0"
---

# Safe Git Operations
Implemented in code: `include/cma/git_safety.hpp`, enforced by `command_policy.cpp`.
- Inspect first: `git status --porcelain`, `git stash list`, branch. Know what is staged, unstaged, untracked and ignored before acting.
- Agent attempts run in a throwaway worktree on a `cma/*` branch (`cma run --isolate`). Failure => delete worktree+branch; the developer tree is never reset, cleaned or staged.
- Hand results back as a patch; `git apply --check` then `git apply` only after explicit approval. Apply is atomic: on conflict nothing changes.
- Forbidden in the agent shell: `git clean`, `reset --hard`, `checkout -- .`, `restore` of the worktree, `stash drop/clear`, force push, `add -A/./-u`, `commit -a/--amend/--no-verify`, history rewriting, `rm -rf` on non-plain-relative paths.
- Commits need explicit approval (`--allow-commit`), explicit paths, a message that says what changed.
- Never touch `.git/` directly.
