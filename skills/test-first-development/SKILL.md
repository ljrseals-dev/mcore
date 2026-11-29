---
name: test-first-development
description: Test-first workflow: write a failing test, confirm failure, implement the minimum change, rerun, check regressions and edge cases, with exact test evidence.
license: LicenseRef-Proprietary
metadata:
  author: Lewis James Seals Jr.
  origin: original (references DemoLab concepts; no upstream text copied)
  version: "1.0.0"
---

# Test-First Development
1. State the behavior and its contract in one sentence.
2. Write the failing test (include boundary, error and hostile-input cases). Run it. Confirm it fails for the RIGHT reason (quote the failure).
3. Implement the minimum change. Run the new test, then the full suite.
4. Add regression tests for every bug found. Keep tests deterministic, hermetic, and fast (temp dirs, no network).
5. Edge checklist: empty, one, max, off-by-one, overflow, invalid UTF-8/binary, concurrent use, partial failure, resource exhaustion.
6. Report exact commands and exit codes. A test that was never run is not evidence.
