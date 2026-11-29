# M·CORE Neuro-Symbolic Verifier — Package

*Generated 2026-11-29. Research prototype; tested only against a scripted fake model and the README sample from MotoFanRu/IDA_Decompiler_M-CORE.*

## 1. Idea
A deterministic decompiler (the MotoFanRu M·CORE IDA plugin: lift → optimise → structure → emit C) is the source of truth. An LLM proposes names, struct fields and types, which the decompiler's own output cannot recover (everything is `int`, args are `a1…`). A deterministic verifier accepts or rejects each proposal against facts parsed from the pseudocode, and rejections are fed back to the model.

## 2. Architecture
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

## 3. Files
| File | Role |
|---|---|
| verifier2.py | Parser, gates, rename + semantic gate |
| driver.py | `run_loop(code, model_fn)` feedback loop |
| test_verifier2.py, test_driver.py | 7 + 6 tests |
| verifier.py, test_verifier.py | Earlier IR-based prototype (mock IR, superseded) |
| proposer_prompt.md | System prompt + JSON contract |

## 4. Gates implemented
- Rename: target must exist, valid identifier, not a C keyword, no collision
- Type: size >= widest observed dereference
- Struct field: offset and width must match an actual dereference
- Function rename: argument count must match the call
- Contested names: highest confidence wins
- Semantic: only identifiers may change (token-skeleton equality)

## 5. Known limits
- One function at a time; no cross-function memory yet
- Regex parser tuned to one sample; needs real output (var_<off>, goto, __asm)
- Decompiler has no type recovery, so type checks use dereference widths only
- Needs licensed IDA Pro 9.4 (Linux) to generate real input
- Never run against a real LLM
- Tests ran in a sandbox single namespace; run `python test_driver.py` locally to confirm
- Firmware samples may carry licensing limits

## 6. Next steps
1. Run on real decompiler output; harden the parser
2. Cross-function fact store (global max-width gate from verifier.py)
3. Real model integration; track acceptance rate per round as the first metric

## 7. Proposer prompt
# LLM Proposer Prompt (for verifier2.py)

## System prompt

You are a reverse-engineering assistant. You are given C pseudocode produced by a
deterministic M-CORE decompiler (Motorola feature-phone firmware, 32-bit, big-endian).
The decompiler recovers control flow but NOT names or types: every value is `int`,
arguments are `a1, a2...`, locals are `v1...` or `var_<off>`.

Your job: propose better names and struct layouts. You are ADVISORY ONLY. A
deterministic verifier will reject anything that contradicts the code, so do not guess
wildly. Propose only what the code supports.

Rules:
1. Output ONLY a JSON object matching the contract below. No prose, no markdown fences.
2. Never change logic, constants, or control flow. You may only propose:
   - rename_var:   rename an existing argument/local (target must appear in the code)
   - rename_func:  rename a called function (target must be called in this code)
   - set_type:     a C type for a variable, size >= widest dereference of that variable
   - struct_field: a field at (base variable, byte offset, width) that the code ACTUALLY
                   dereferences, e.g. `*(int *)(a1 + 28)` -> offset 28, size 4
3. New names must be valid C identifiers, not C keywords, and must not already
   appear in the code.
4. confidence is 0.0-1.0. Use < 0.5 when you are guessing from naming alone; such
   proposals are discarded. Use >= 0.8 only when the code shows direct evidence
   (e.g. a call to a function whose name states its purpose).
5. rationale: one short sentence citing the evidence in the code. Required.
6. Prefer fewer, well-evidenced proposals over many speculative ones.
7. If you have no well-supported proposals, return {"proposals": []}.

## JSON contract

{
  "function": "<name as shown in code>",
  "proposals": [
    {"kind": "rename_var",   "target": "a1", "value": {"name": "state"},                       "confidence": 0.7, "rationale": "..."},
    {"kind": "rename_func",  "target": "UIS_Delete", "value": {"name": "ui_delete", "argc": 1}, "confidence": 0.6, "rationale": "..."},
    {"kind": "set_type",     "target": "a1", "value": {"ctype": "ptr"},                        "confidence": 0.8, "rationale": "..."},
    {"kind": "struct_field", "target": "a1", "value": {"field": "ui_handle", "offset": 28, "size": 4}, "confidence": 0.7, "rationale": "..."}
  ]
}

Allowed ctype values: char, u8, s8, short, u16, s16, int, u32, s32, ptr.
rename_func.argc is optional; if given it must equal the number of arguments at the call.

## User prompt template

Decompiled function:
```
{PSEUDOCODE}
```
Known context (optional, may be empty): {CONTEXT}
Previously rejected proposals and reasons (optional): {FEEDBACK}

Return the JSON object only.

## Feedback loop

On each iteration, fill {FEEDBACK} with lines from the verifier's rejected list:
  `rename_var a1 -> a2: name collision`
  `struct_field a1 +32/4: offset never accessed`
The model should not repeat a rejected proposal; it may propose a corrected one.
Stop when an iteration yields no newly accepted proposals or after 3 rounds.


## 8. Source: verifier2.py
```python
"""
Verifier v2: works on M-CORE decompiler PSEUDOCODE TEXT (no IR export needed).
Facts extracted: functions, args, locals, struct-field accesses (base+offset, width),
call names/arg counts. Proposer (LLM) suggests renames/types/struct fields; this
file accepts/rejects with reasons. Stdlib only.
"""
import re, json

CTYPE_SIZE = {"char":1,"u8":1,"s8":1,"short":2,"u16":2,"s16":2,
              "int":4,"u32":4,"s32":4,"ptr":4}
C_KEYWORDS = {"int","char","short","long","if","else","for","while","return","void",
              "struct","union","enum","static","const","signed","unsigned","switch",
              "case","break","default","do","goto","sizeof","typedef","volatile"}
WIDTH_OF = {"char":1,"unsigned char":1,"short":2,"unsigned short":2,
            "int":4,"unsigned int":4,"unsigned":4,"long":4}

FUNC_RE  = re.compile(r'^\s*(?:\w+\s+)+?(\w+)\s*\(([^)]*)\)\s*\{?\s*$')
LOCAL_RE = re.compile(r'^\s*(?:int|unsigned int|char|short)\s+((?:\w+\s*,?\s*)+);')
# *(int *)(a1 + 28)   or   *(short *)v3   -> cast type, base, optional offset
DEREF_RE = re.compile(r'\*\(\s*((?:unsigned\s+)?\w+)\s*\*\s*\)\s*\(?\s*(\w+)\s*(?:\+\s*(0x[0-9a-fA-F]+|\d+))?\s*\)?')
CALL_RE  = re.compile(r'\b([A-Za-z_]\w*)\s*\(([^()]*)\)')
IDENT_RE = re.compile(r'\b[A-Za-z_]\w*\b')

def parse(text):
    """Return facts dict for one function's pseudocode."""
    lines = text.strip().splitlines()
    f = {"name": None, "args": [], "locals": [], "derefs": [], "calls": [], "idents": set()}
    for ln in lines:
        m = FUNC_RE.match(ln)
        if m and f["name"] is None and not ln.strip().startswith(("if","while","return")):
            f["name"] = m.group(1)
            f["args"] = [a.strip().split()[-1] for a in m.group(2).split(",") if a.strip()]
            continue
        m = LOCAL_RE.match(ln)
        if m:
            f["locals"] += [x.strip() for x in m.group(1).split(",") if x.strip()]
            continue
        for d in DEREF_RE.finditer(ln):
            ty, base, off = d.group(1), d.group(2), d.group(3)
            f["derefs"].append({"base": base, "offset": int(off,0) if off else 0,
                                "width": WIDTH_OF.get(ty, 4)})
        for c in CALL_RE.finditer(ln):
            nm = c.group(1)
            if nm in C_KEYWORDS or nm == f["name"]: continue
            args = [a for a in c.group(2).split(",") if a.strip()]
            f["calls"].append({"name": nm, "argc": len(args)})
        f["idents"].update(IDENT_RE.findall(ln))
    return f

def check(f, prop, taken):
    k, t, v = prop["kind"], prop["target"], prop["value"]
    known = set(f["args"]) | set(f["locals"])
    if k == "rename_var":
        if t not in known: return False, f"unknown variable {t}"
        n = v.get("name","")
        if not n.isidentifier() or n[0].isdigit(): return False, "bad identifier"
        if n in C_KEYWORDS: return False, "C keyword"
        if n in f["idents"] or n in taken: return False, "name collision"
        return True, "ok"
    if k == "set_type":
        sz = CTYPE_SIZE.get(v.get("ctype"))
        if sz is None: return False, "unknown ctype"
        ws = {d["width"] for d in f["derefs"] if d["base"] == t and d["offset"] == 0}
        if ws and max(ws) > sz: return False, f"type size {sz} < access width {max(ws)}"
        return True, "ok"
    if k == "struct_field":
        seen = {d["offset"]: d["width"] for d in f["derefs"] if d["base"] == t}
        off, size = v.get("offset"), v.get("size")
        if off not in seen: return False, "offset never accessed"
        if seen[off] != size: return False, f"size {size} != observed {seen[off]}"
        return True, "ok"
    if k == "rename_func":
        c = [x for x in f["calls"] if x["name"] == t]
        if not c: return False, f"{t} not called here"
        n = v.get("name","")
        if not n.isidentifier() or n in C_KEYWORDS: return False, "bad function name"
        if "argc" in v and v["argc"] != c[0]["argc"]: return False, f"argc {v['argc']} != observed {c[0]['argc']}"
        return True, "ok"
    return False, "unknown kind"

def verify(pseudocode, proposals, min_conf=0.5):
    """Order-independent within a function: highest confidence wins a contested name."""
    f = parse(pseudocode)
    accepted, rejected, taken = [], [], {}
    for p in sorted(proposals, key=lambda p: -p["confidence"]):
        if p["confidence"] < min_conf: rejected.append((p, "low confidence")); continue
        ok, why = check(f, p, taken)
        if ok:
            accepted.append(p)
            if p["kind"].startswith("rename"): taken[p["value"]["name"]] = p["target"]
        else: rejected.append((p, why))
    return f, accepted, rejected

def apply_renames(pseudocode, accepted):
    """Semantic-equivalence gate: only whole-word identifier substitution, nothing else."""
    out = pseudocode
    for p in accepted:
        if p["kind"] in ("rename_var","rename_func"):
            out = re.sub(rf'\b{re.escape(p["target"])}\b', p["value"]["name"], out)
    return out

def only_identifiers_changed(before, after):
    """Strip identifiers from both; the remaining token skeleton must be identical."""
    sk = lambda s: IDENT_RE.sub("ID", s)
    return sk(before) == sk(after)

```

## 9. Source: driver.py
```python
"""
Loop driver: LLM proposer <-> deterministic verifier (verifier2.py).
Plug any model in via `model_fn(prompt:str) -> str` (must return the JSON text).
Stdlib only.
"""
import json, re
from verifier2 import verify, apply_renames, only_identifiers_changed

USER_TMPL = """Decompiled function:
```
@@CODE@@
```
Known context (optional, may be empty): @@CONTEXT@@
Previously rejected proposals and reasons (optional): @@FEEDBACK@@

Return the JSON object only."""

def _extract_json(text):
    """Tolerate fences/prose around the JSON object."""
    text = text.strip()
    m = re.search(r"\{.*\}", text, re.S)
    if not m: raise ValueError("no JSON object in reply")
    return json.loads(m.group(0))

def _valid_shape(p):
    return (isinstance(p, dict) and p.get("kind") in
            ("rename_var","rename_func","set_type","struct_field")
            and isinstance(p.get("target"), str) and isinstance(p.get("value"), dict)
            and isinstance(p.get("confidence"), (int, float)))

def _sig(p):
    return json.dumps([p["kind"], p["target"], p["value"]], sort_keys=True)

def run_loop(code, model_fn, system_prompt="", context="", max_rounds=3, min_conf=0.5):
    accepted_all, rejected_log, feedback = [], [], []
    seen_rejected, seen_accepted = set(), set()
    current = code
    for rnd in range(1, max_rounds + 1):
        prompt = system_prompt + "\n\n" + (USER_TMPL
            .replace("@@CODE@@", code)
            .replace("@@CONTEXT@@", context or "none")
            .replace("@@FEEDBACK@@", "\n".join(feedback) or "none"))
        try:
            doc = _extract_json(model_fn(prompt))
        except Exception as e:
            rejected_log.append({"round": rnd, "error": f"bad reply: {e}"}); break
        props = [p for p in doc.get("proposals", []) if _valid_shape(p)]
        # drop repeats of anything already decided
        fresh = [p for p in props if _sig(p) not in seen_rejected | seen_accepted]
        # re-verify against ORIGINAL code, with prior accepted names reserved
        _, acc, rej = verify(code, accepted_all + fresh, min_conf)
        new_acc = [p for p in acc if _sig(p) not in seen_accepted]
        for p in new_acc: seen_accepted.add(_sig(p))
        feedback = []
        for p, why in rej:
            s = _sig(p)
            if s in seen_accepted: continue
            seen_rejected.add(s)
            tgt = p["value"].get("name") or p["value"].get("field") or p["value"].get("ctype")
            feedback.append(f'{p["kind"]} {p["target"]} -> {tgt}: {why}')
            rejected_log.append({"round": rnd, "proposal": p, "reason": why})
        accepted_all = acc
        if not new_acc: break          # converged: nothing new this round
    out = apply_renames(code, accepted_all)
    assert only_identifiers_changed(code, out), "semantic gate failed"
    return {"accepted": accepted_all, "rejected": rejected_log, "rewritten": out, "rounds": rnd}

class ScriptedModel:
    """Fake model for tests: returns canned replies in order (last one repeats)."""
    def __init__(self, replies): self.replies, self.i, self.prompts = replies, 0, []
    def __call__(self, prompt):
        self.prompts.append(prompt)
        r = self.replies[min(self.i, len(self.replies) - 1)]; self.i += 1
        return r if isinstance(r, str) else json.dumps(r)

if __name__ == "__main__":
    print("Use run_loop(code, model_fn). See test_driver.py for examples.")

```
