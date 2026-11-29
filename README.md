# M·CORE Neuro-Symbolic Verifier

*Research prototype; tested only against a scripted fake model and the README sample from MotoFanRu/IDA_Decompiler_M-CORE.*

## Idea
A deterministic decompiler (the MotoFanRu M·CORE IDA plugin: lift → optimise → structure → emit C) is the source of truth. An LLM proposes names, struct fields and types, which the decompiler's own output cannot recover (everything is `int`, args are `a1…`). A deterministic verifier accepts or rejects each proposal against facts parsed from the pseudocode, and rejections are fed back to the model.

## Architecture
```
IDA 9.4 + mcore_decompiler (F5)  ->  pseudocode text
        |                                  ^
        v                                  | rejection feedback
   verifier2.parse  ->  facts      LLM proposer (prompt below)
        |                                  |
        +---- verify(proposals) <----------+
        v
   accepted -> apply_renames -> only_identifiers_changed (semantic gate)
```

## Files
| File | Role |
|---|---|
| verifier2.py | Parser, gates, rename + semantic gate |
| driver.py | `run_loop(code, model_fn)` feedback loop |
| test_verifier2.py, test_driver.py | 7 + 6 tests (not included in this minimal package) |
| proposer_prompt.md | System prompt + JSON contract |

## Gates implemented
- Rename: target must exist, valid identifier, not a C keyword, no collision
- Type: size >= widest observed dereference
- Struct field: offset and width must match an actual dereference
- Function rename: argument count must match the call
- Contested names: highest confidence wins
- Semantic: only identifiers may change (token-skeleton equality)

## Known limits
- One function at a time; no cross-function memory yet
- Regex parser tuned to one sample; needs real output (var_<off>, goto, __asm)
- Decompiler has no type recovery, so type checks use dereference widths only
- Needs licensed IDA Pro 9.4 (Linux) to generate real input
- Never run against a real LLM
- Firmware samples may carry licensing limits

## Next steps
1. Run on real decompiler output; harden the parser
2. Cross-function fact store (global max-width gate)
3. Real model integration; track acceptance rate per round as the first metric

## Usage
```python
from driver import run_loop, ScriptedModel
from verifier2 import verify, apply_renames

# See driver.py and the prompt for full usage
```

## License
Research prototype. Use at your own risk.
