---
name: debugging
description: Root-cause debugging without guesswork: reproduce, instrument, form and test hypotheses, handle race conditions, memory defects, numerical errors and state corruption.
license: LicenseRef-Proprietary
metadata:
  author: Lewis James Seals Jr.
  origin: original (references DemoLab concepts; no upstream text copied)
  version: "1.0.0"
---

# Debugging
1. Reproduce reliably (smallest input, fixed seed, pinned threads). If you cannot reproduce, say so and add instrumentation, don't guess.
2. Write the observation down: expected vs actual, first bad state.
3. Hypothesize; each hypothesis must predict something you can check. Bisect (git bisect, input halving, binary search over code).
4. Tools: sanitizers (ASan, UBSan, TSan), valgrind, `-fsanitize=thread`, gdb watchpoints, assertions, log at boundaries.
5. Classes to consider: data race, lock-order inversion, use-after-free, off-by-one, signed overflow, uninitialized read, float accumulation/rounding, stale cache/state, ignored error return.
6. Fix the root cause, add the regression test that failed before, rerun the whole suite. Describe why the symptom appeared where it did.
