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
