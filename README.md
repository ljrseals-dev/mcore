# M·CORE Neuro-Symbolic Verifier (C++)

Copyright Lewis James Seals Jr. Do not remove.

Research prototype that turns the Python M·CORE verifier loop into a **working C++20 strategy**, aligned with:

- **[coding-agent](https://github.com/ljrseals-dev/coding-agent)** — pure C++20, no third-party deps, evidence over claims, tool contract, isolation.
- **[5-Senses](https://github.com/ljrseals-dev/5-Senses)** — classical-first: neural is advisory only; symbolic gates are the source of truth; every accepted fact carries confidence + provenance.

## Idea

```
IDA Module (disasm)  ─┐
                      ├─► DualIdaSource ─► FunctionView
IDA Decompiler (F5)  ─┘         │
                                ▼
                     parse_pseudocode → Facts
                                │
              LLM proposer ──► verify / verify_many ──► Memory
                                │              ▲
                                └─ feedback ───┘
                                ▼
                     apply_renames + only_identifiers_changed
```

There are **two IDA surfaces**. The architecture never assumes a single plugin or process:

| Surface | Repo / plugin | Role in this loop |
|---------|---------------|-------------------|
| **Module** | `IDA_Module_M-CORE` | Disassembly, registers, basic blocks (optional disasm text) |
| **Decompiler** | `IDA_Decompiler_M-CORE` | F5 structured C pseudocode — **preferred source of truth** |

`DualIdaSource` merges both: prefers decompiler pseudocode, keeps module disasm when present.

## Gates (symbolic core)

- **Rename**: target must exist, valid identifier, not a C keyword, no collision.
- **Type**: size ≥ widest observed dereference (local + global max-width across functions).
- **Struct field**: offset and width must match an actual dereference.
- **Function rename**: argument count must match the call site.
- **Contested names**: highest confidence wins.
- **Cross-function Memory**: shared function renames / struct fields / global types; near-ties go to human review; stronger facts can override weaker ones.
- **Semantic**: after accepted renames, the token skeleton (identifiers stripped) must be identical.

## Layout

```
include/nsv/   facts, proposal, gates, memory, verify, loop, ida, json
src/           implementations + main CLI
tests/         hermetic unit tests (no network, no IDA)
prompts/       proposer system prompt (same contract as the Python package)
```

## Build & test

```bash
cmake -S . -B build && cmake --build build
./build/nsv_tests          # all checks must pass
./build/nsv verify sample.c --script replies.json
./build/nsv dual --decomp-dir dumps/pseudo --module-dir dumps/disasm
```

## Integration with coding-agent

- `ModelFn` is a thin `std::function<std::string(const std::string&)>`. Wrap a `cma::Provider` by taking `Turn::text`.
- `IdaSource` can later become a tool (`read_ida_function`) inside a coding-agent `ToolBox` for a dedicated `Mode::Research` or a new `Mode::Verify`.
- Evidence discipline matches coding-agent: rejections and acceptance reasons are logged; the model never asserts “all tests pass” without the gate results.

## Integration with 5-Senses

- Neural proposals are **advisory**; the deterministic gates are the classical core.
- `Memory` persists accepted facts with `source_function` + `score` (confidence + evidence bonus) — provenance on every fact.
- Truth-status vocabulary can be layered later (`OFFICIAL` = gate-accepted, `PLAUSIBLE` = high-confidence but unproven name, etc.).

## Known limits

- Parser is regex-tuned to the public README sample; real `var_<off>`, nested casts, `goto`, `__asm` need hardening on real IDA 9.4 output.
- No live IDA IPC yet — file dumps or fixtures only.
- Never run against a real LLM in this package; use `--script` or wire a local OpenAI-compatible server the same way coding-agent does.
- One commercial IDA Pro 9.4 license (Linux) is required to produce real input; the dual-surface design still applies if you also keep the older module dumps.

## Next steps

1. Harden `parse_pseudocode` on real F5 output.
2. Optional headless IDA JSON export (IR or pseudocode) behind `IdaSource`.
3. Wire `ModelFn` to coding-agent’s local backend for end-to-end runs.
4. Persist `Memory` across sessions and inject into 5-Senses archive/expert rules.
