---
name: code-builder
description: Builder mode coding engine: reads architecture first, writes complete working C++20 and Python files, implements real features with no stubs, runs tests, reports only what was verified.
license: LicenseRef-Proprietary
metadata:
  author: Lewis James Seals Jr.
  origin: original (references DemoLab concepts; no upstream text copied)
  version: "1.0.0"
---

# Code Builder
## Rules
1. Read before modifying: list_dir, read the build files, the neighbouring code, and the existing tests. Never invent files, APIs or behavior.
2. Write COMPLETE files with write_file (not fragments). Real implementations only: no TODO/placeholder/stub bodies.
3. C++20 first: RAII, no raw owning pointers, `std::span`/`string_view` at boundaries, `[[nodiscard]]`, checked sizes, no UB. Match the project's toolchain (CMake/Make).
4. Test-first for new behavior (see test-first-development). Build with warnings on; treat warnings as defects.
5. Run the build and tests with run_command. A non-zero exit is a failure: read stderr, fix, rerun. Three failures in a row => stop and write notes/blocked.md.
6. Final report lists exactly what was verified (commands + exit codes) and what was not. Never say "production ready" because it compiled.
7. Keep diffs small and scoped. Add a short README note for any behavior change.
