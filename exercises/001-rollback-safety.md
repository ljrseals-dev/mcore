# Exercise 001 - Make the agent's rollback safe (Sunday, difficulty 3/5)
Target: ljrseals-dev/bug-tracer harness.py runs `git checkout -- . && git clean -fdq` after a failed patch (also `git add -A` on success, and `| tail` after the build, which masks the exit code).
Deliver FIRST (no code yet): 1) root cause, 2) threat model (staged / unstaged / untracked / ignored), 3) design, 4) at least 4 test scenarios written before implementation.
Then implement narrowly in harness.py, with tests, a short README note and test evidence.
Reference for comparison AFTER you submit: src/git_safety.cpp and tests/test_main.cpp (git_* tests) show one C++ take; yours is graded on its own merits.
