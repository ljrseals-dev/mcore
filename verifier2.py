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
