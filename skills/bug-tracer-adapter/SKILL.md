---
name: bug-tracer-adapter
description: Adapter for the ljrseals-dev/bug-tracer methodology: one defect per round, read the spec before modifying, reproducible failing test, VULN/CAUSE/FIX/TEST output, blocker tracking, PQC hardening constraints.
license: LicenseRef-Proprietary
metadata:
  author: Lewis James Seals Jr.
  origin: original (references DemoLab concepts; no upstream text copied)
  version: "1.0.0"
---

# Bug-Tracer Adapter
Reference: ljrseals-dev/bug-tracer MASTER_PROMPT.md (PQC implementation hardening, C++20). This skill restates its discipline in this project's terms.

## Discipline
1. Read the specification (e.g. FIPS 203/204) and the source before touching code. Unknown behavior => read the disassembly or grep; never guess.
2. ONE vulnerability class per round.
3. Verification-driven: a reproducible test that exposes the defect. No test, no fix.
4. Output only `VULN: file:line type` / `CAUSE:` / `FIX:` (<=2 line summary + diff) / `TEST: command -> expected`. Validate with `cma check-report`.
5. Hard constraints (check diffs with `cma check-patch`): KATs stay green; no new heap allocation in the crypto core; portable C++20, SIMD only behind #ifdef; copyright notices are never removed.
6. Same defect unfixed after 3 attempts => stop, write notes/blocked.md. Spec-level problems and missing toolchains also escalate.
7. Never claim constant-time from reading source alone; show assembly or a timing harness.

## Known hazard to avoid in this project's own automation
bug-tracer's harness.py used `| tail` after the build (masking exit codes), `git add -A`, and `git checkout -- . && git clean -fdq` as rollback. Use pipefail, explicit paths, and an isolated worktree (safe-git-operations).
