# Code-Mentor-Agent
Copyright Lewis James Seals Jr. Do not remove.

A C++20 coding agent that **actually codes** (read -> write complete files -> build -> test), plus an engineering **mentor** that trains you with a daily exercise loop. Built on the discipline of `ljrseals-dev/bug-tracer` (read before modify, one defect per round, verification-driven, VULN/CAUSE/FIX/TEST, 3-strike blockers) and the skill format of `google-gemini/demolab`.

## Quick start
```bash
make test                 # build + 237 checks (or: cmake -S . -B build && cmake --build build && ./build/cma_tests)
make asan                 # same under AddressSanitizer + UBSan
# Fully offline: start any local model server with an OpenAI-compatible API, e.g.
#   llama-server -m qwen2.5-coder-7b-instruct-q4_k_m.gguf --jinja -c 16384     (default http://127.0.0.1:8080)
#   or Ollama (CMA_LOCAL_BASE=http://127.0.0.1:11434 CMA_LOCAL_MODEL=qwen2.5-coder)
./build/cma run --mode builder --workdir ~/myproj --isolate \
  --task "Add a bounded ring buffer with tests"
# Optional cloud backend instead:  export ANTHROPIC_API_KEY=...   (or --backend anthropic)

./build/cma exercise start --dir ~/train/today      # generates today's exercise
./build/cma exercise grade --dir ~/train/today --record
```
POSIX only (Linux/macOS/WSL). No third-party C++ dependencies. **Offline by default**: with no API key set, `cma run` talks to a model server on localhost (no internet, no libcurl needed). A C++ program cannot write code without a model, so you supply the weights; the bot supplies the tools, safety, grading and verification.

## Modes
| Mode | Tools | Purpose |
|---|---|---|
| training (default for mentor) | read_file, list_dir | exercises, hints, grading; never does your work |
| builder | read_file, write_file, list_dir, run_command | writes and verifies code |
| critic | read_file, list_dir, run_command | independent review; re-runs claims; cannot write |
| research | read_file, list_dir | evidence-first investigation |

## How the bot codes safely
- **Tool contract** = bug-tracer's: `run_command`, `read_file`, `write_file` (complete files, atomic, must read an existing file first), `list_dir`; all paths confined to the workspace (symlink-aware); `.git` is protected.
- **Isolation**: `--isolate` runs the agent in a throwaway `git worktree` on a `cma/*` branch. Your tree is never reset, cleaned or staged. You review the patch, then `cma apply ... --approve` (atomic `git apply`) or `cma discard`. This replaces the `git checkout -- . && git clean -fdq` / `git add -A` pattern; `characterization_legacy_rollback_destroys_user_state` documents what the old rollback destroys.
- **Command policy**: denies destructive git, `rm -rf` outside plain relative paths, nested shells, command substitution, network tools. Commands run with `pipefail` and a timeout, so `build | tail` cannot mask a failure.
- **Evidence, not claims**: every run ends with an EVIDENCE block built from the tool log. "All tests pass" with no command run is shown as "nothing was run".
- **Guards**: 3 consecutive failures, an identical-call loop, or step budget exhaustion stops the run and appends to `notes/blocked.md`.
- **bug-tracer gates**: `cma check-patch FILE` (no new heap allocation in crypto core, SIMD only under `#ifdef`, copyright not removed, no stubs) and `cma check-report FILE` (VULN/CAUSE/FIX/TEST only).

## Mentor (native exercise engine, no LLM needed)
`cma exercise start` writes a real exercise into a folder: starter code with planted bugs, a brief, and a tests/ scaffold. Hidden test harnesses stay inside the binary. `cma exercise grade` compiles your work with `-Wall -Wextra` plus AddressSanitizer/UBSan (ThreadSanitizer for the concurrency exercise), runs the hidden tests, then **mutation-tests your own tests**: your `tests/learner_tests.cpp` must pass on your code and fail on faulty variants of a reference solution. Scores: correctness = hidden tests passed, security = sanitizer-clean, testing = mutants killed, clarity = heuristic (warnings, function length, complexity reduction for refactors; this one is a proxy, not a judgment). Monday is graded by matching your `findings.md` line numbers and keywords against planted defects (false positives cost points). Exercises: Mon critique, Tue ring buffer, Wed refactor, Thu debug (logic + data race), Fri parser security. Sat design and Sun own-repos are graded manually with `cma score`. The hint ladder is enforced in code (`cma exercise hint`: solution is only written at hint 3). One exercise per weekday exists so far; rotate in more by adding entries to `src/exercise_bank.cpp` (each entry is validated by tests: starter must fail, reference must pass clean).

`cma today`, `cma score ...`, `cma weekly`, `progress.md`. Hint ladder (solution locked until level 3), 1-5 scores in four categories, +1 difficulty after three consecutive sessions with 4+ everywhere, remedial flag on any 1-2. Prompts: `agents/mentor.md`; exercises: `exercises/`. Exercise 001 (rollback safety) is pre-loaded.

## Layout
```
include/cma, src/      C++20 core (json, sandbox, tools, command_policy, git_safety, constraints, skills, llm, agent, mentor) + main
tests/test_main.cpp    33 tests / 237 checks, hermetic (temp dirs and temp git repos)
skills/                12 original SKILL.md files (DemoLab-compatible format)
agents/                mode prompts + orchestrator routing contract
exercises/, progress.md, notes/blocked.md
upstream/demolab/UPSTREAM.md    provenance; nothing vendored
```

## Provider protocol
The default is the **offline local backend** (`src/local.cpp`, OpenAI-compatible `/v1/chat/completions` with tool calls: llama.cpp `llama-server --jinja`, Ollama, LM Studio, vLLM; env `CMA_LOCAL_BASE`, `CMA_LOCAL_MODEL`, `CMA_LOCAL_KEY`, flags `--local-url`, `--model`). The optional cloud backend is the **native C++ Anthropic client** (`src/anthropic.cpp`): sockets for `http://` (tested against a local mock, content-length and chunked), libcurl for `https://` (auto-detected by the Makefile/CMake; if libcurl headers are missing, `https://` fails with a clear message and you can point `CMA_API_BASE` at an http gateway). Env: `ANTHROPIC_API_KEY`, `CMA_MODEL`, `CMA_API_BASE`, `CMA_MAX_TOKENS`. For any other backend, `--provider-cmd` receives `{"system","messages","tools"}` on stdin and prints `{"text","tool_calls":[{"id","name","arguments"}]}`. Any model/backend can be wired in; `--script FILE` replays a JSON array of turns for dry runs.

## Known limits (read these)
- The command policy is a denylist, not a sandbox. Real isolation = the worktree plus a container/VM; do not run untrusted tasks on a machine with secrets.
- Path confinement is check-then-use (TOCTOU) and POSIX-only.
- The worktree starts from `HEAD`: uncommitted work is not visible to the agent, and applying its patch onto a conflicting dirty tree is refused (nothing changes).
- The native client's HTTPS path (libcurl) and real API responses were not exercised here (no libcurl headers and no network in the build environment); the request/response handling is tested against a local mock server. Verify with a real key before relying on it.
- The local backend is tested against a mock server (payload shape, tool-call round trip, full agent run with no key), not against a real model here. Tool use quality depends on the model: use a coder/instruct model whose chat template supports tool calls; small models may emit malformed calls (the agent reports them as tool errors and the 3-strike stop applies).
- Hidden exercise tests are compiled into the binary, so they are hidden from the CLI, not secret from someone who reads the source.
- Skill selection is keyword overlap, not semantic.
- `cma check-patch` heap/SIMD rules are regex heuristics ported from bug-tracer's harness; they flag, they do not prove.
