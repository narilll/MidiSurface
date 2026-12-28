#!/usr/bin/env python3
"""Static cross-check of the Reason codec (no Lua on this Mac, nothing runs in Reason).

Run: python3 -I integrations/reason/test/selfcheck.py
"""
import re, shutil, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent / "Remote"
CODEC = ROOT / "Codecs" / "Lua Codecs" / "MidiSurface"
MAPS = ROOT / "Maps" / "MidiSurface"

# Expected CC table (MIDI channel 2 = status B1): docs/superpowers/specs/2026-12-28-reason-template-design.md
# kind: val = continuous 0-127, mom = momentary button, tog = toggle (press+release pulse, 127/0 out),
#       pm = handled only in remote_process_midi (Tempo -/+ -> "Tempo Delta" item)
REASON = {14: ("Play", "mom"), 15: ("Stop", "mom"), 16: ("Rec", "tog"), 17: ("Precount", "tog"),
          18: ("Loop", "tog"), 19: ("Click", "tog"), 20: ("Tap", "mom"), 21: ("Tempo -", "pm"),
          22: ("Tempo +", "pm"), 31: ("Track Prev", "mom"), 32: ("Track Next", "mom"),
          33: ("Patch Prev", "mom"), 34: ("Patch Next", "mom"), 35: ("Page Prev", "mom"),
          36: ("Page Next", "mom"), 37: ("Undo", "mom"), 38: ("Redo", "mom"), 39: ("Bar Prev", "mom"),
          40: ("Bar Next", "mom"), 58: ("New Dub", "mom"), 59: ("New Alt", "mom")}
for i in range(1, 9):
    REASON[22 + i] = (f"Knob {i}", "val")
    REASON[109 + i] = (f"Button {i}", "tog")
MIXER = {102: ("Bank Prev", "mom"), 103: ("Bank Next", "mom"), 104: ("Master", "val"),
         105: ("All Mutes Off", "mom"), 106: ("All Solo Off", "mom")}
for i in range(1, 9):
    MIXER[41 + i] = (f"Level {i}", "val")
    MIXER[49 + i] = (f"Pan {i}", "val")
    MIXER[69 + i] = (f"FX1 {i}", "val")
    MIXER[77 + i] = (f"FX2 {i}", "val")
    MIXER[85 + i] = (f"Mute {i}", "tog")
    MIXER[93 + i] = (f"Solo {i}", "tog")
MODELS = {"MidiSurface Reason": REASON, "MidiSurface Reason Mixer": MIXER}
KEYBOARD_ITEMS = {"Keyboard", "Pitch Bend", "Mod Wheel", "Tempo Delta"}

errors = []
def err(msg): errors.append(msg)

def entries(text, var):
    """Entry lines of `local <var> = {` ... `}` as dicts."""
    m = re.search(r"\b%s = \{\n(.*?)\n  \}" % var, text, re.S)
    if not m:
        err(f"no `{var}` table"); return []
    out = []
    for line in m.group(1).splitlines():
        line = line.strip()
        if not line.startswith("{"): continue
        d = {}
        for k, a, b in re.findall(r'(\w+)=(?:"([^"]*)"|(-?\d+))', line):
            d[k] = a if a or not b else b
        out.append(d)
    return out

def balanced(text):
    t = re.sub(r"--[^\n]*", "", text)
    t = re.sub(r'"[^"\n]*"', '""', t)
    depth = 0
    for w in re.findall(r"\b(function|if|for|while|end)\b", t):
        depth += -1 if w == "end" else 1
        if depth < 0: return False
    return depth == 0

items_of = {}
for model, table in MODELS.items():
    src = (CODEC / f"{model}.lua").read_text()
    if not balanced(src): err(f"{model}.lua: unbalanced function/if/for/while ... end")
    items = entries(src, "items"); ins = entries(src, "inputs"); outs = entries(src, "outputs")
    names = [i["name"] for i in items]
    if len(names) != len(set(names)): err(f"{model}: duplicate item names")
    items_of[model] = {i["name"]: i for i in items}
    toggles = {int(c): n for c, n in re.findall(r'\[(\d+)\] = "([^"]+)"', src.split("function remote_init")[0])}
    for cc, (name, kind) in sorted(MODELS[model].items()):
        h = "b1 %02x " % cc
        if kind == "pm":
            if not re.search(r"(TEMPO_DOWN_CC|TEMPO_UP_CC) = %d\b" % cc, src): err(f"{model}: CC {cc} ({name}) not handled in remote_process_midi")
            continue
        it = items_of[model].get(name)
        if not it: err(f"{model}: CC {cc}: no item '{name}'"); continue
        want_in = "value" if kind == "val" else "button"
        if it.get("input") != want_in or it.get("output") != "value": err(f"{model}: item '{name}' needs input={want_in} output=value")
        pin = [e for e in ins if e["pattern"].startswith(h)]
        pout = [e for e in outs if e["pattern"].startswith(h)]
        if not pin or {e["name"] for e in pin} != {name}: err(f"{model}: CC {cc}: auto input missing or bound to another item")
        if len(pout) != 1 or pout[0]["name"] != name: err(f"{model}: CC {cc}: needs exactly one auto output for '{name}'")
        elif kind != "val" and pout[0].get("x") != "127*value": err(f"{model}: CC {cc}: button output must send 127*value")
        if (kind == "tog") != (toggles.get(cc) == name): err(f"{model}: CC {cc} ({name}): toggle table mismatch")
    known = {n for n, _ in MODELS[model].values()} | (KEYBOARD_ITEMS if model == "MidiSurface Reason" else set())
    for n in names:
        if n not in known: err(f"{model}: unexpected item '{n}'")
    if model == "MidiSurface Reason":
        for n in KEYBOARD_ITEMS:
            if n not in items_of[model]: err(f"{model}: missing item '{n}'")
        pats = {(e["pattern"], e["name"]) for e in ins}
        for p, n in [("<100x>1 yy zz", "Keyboard"), ("e1 xx yy", "Pitch Bend"), ("b1 01 xx", "Mod Wheel")]:
            if (p, n) not in pats: err(f"{model}: auto input '{p}' for {n} missing")
        if not any(e["pattern"] == "91 xx 00" and e["name"] == "Keyboard" and e.get("note") == "x" and e.get("velocity") == "64" for e in ins): err(f"{model}: Keyboard note-on velocity 0 pattern missing")
        if not any(e["pattern"] == "e1 xx yy" and e.get("value") == "y*128 + x" for e in ins): err(f"{model}: pitch bend value formula")
        if "input" in items_of[model]["Tempo Delta"] and ("min" in items_of[model]["Tempo Delta"] or "max" in items_of[model]["Tempo Delta"]): err(f"{model}: Tempo Delta must have no min/max")
    if len(toggles) != len({c for c, (n, k) in MODELS[model].items() if k == "tog"}): err(f"{model}: toggle table size")

# a CC must not appear twice in one model (distinct CC -> distinct item), and not in both models
if set(REASON) & set(MIXER): err("CC shared between models")
for model, table in MODELS.items():
    names = [n for n, _ in table.values()]
    if len(names) != len(set(names)): err(f"{model}: duplicate item name in expected table")

# remotemaps
for model in MODELS:
    path = MAPS / f"{model}.remotemap"
    lines = path.read_text().split("\n")
    head = {l.split("\t")[0]: l.split("\t")[1:] for l in lines if "\t" in l and not l.startswith(("Map\t", "Scope\t", "Define", "//"))}
    if head.get("Control Surface Model") != [model] or head.get("Control Surface Manufacturer") != ["MidiSurface"]: err(f"{path.name}: header manufacturer/model")
    if "Map Version" not in head: err(f"{path.name}: no Map Version line")
    scope, groups, mapped, n = None, set(), set(), 0
    refpairs = {tuple(l.split("\t")) for l in (Path(__file__).parent / "ref_pairs.tsv").read_text().splitlines() if l and not l.startswith("#")}
    refpairs = {(a, b.rstrip()) for a, b in refpairs}
    for no, l in enumerate(lines, 1):
        if l.startswith("Scope"):
            f = l.split("\t")
            if len(f) != 3 or not all(f[1:]): err(f"{path.name}:{no}: malformed Scope line")
            scope, groups = f[-1], set()
        elif l.startswith("Define Group"):
            f = l.split("\t")
            if len(f) < 3: err(f"{path.name}:{no}: malformed Define Group")
            else: groups = set(f[2:])
        elif l.startswith("Map\t"):
            f = l.split("\t"); n += 1
            if scope is None or len(f) < 4 or not f[1] or not f[3]: err(f"{path.name}:{no}: malformed Map line"); continue
            if f[1] not in items_of[model]: err(f"{path.name}:{no}: item '{f[1]}' not in {model}.lua")
            mapped.add(f[1])
            if f[3].startswith("Page="):
                if f[3][5:] not in groups or (len(f) < 7 or f[6] not in groups): err(f"{path.name}:{no}: Page= / group not defined by this scope's Define Group")
            elif (scope, f[3]) not in refpairs: err(f"{path.name}:{no}: ({scope}, {f[3]}) not in test/ref_pairs.tsv")
            if len(f) > 6 and f[6] and f[6] not in groups: err(f"{path.name}:{no}: unknown group '{f[6]}'")
        elif l.strip() and not l.startswith("//") and "\t" in l and l.split("\t")[0] not in head:
            err(f"{path.name}:{no}: unrecognised line")
        elif re.search(r"^ +\S", l): err(f"{path.name}:{no}: space-indented line (TAB required)")
    miss = [n_ for n_ in items_of[model] if n_ not in mapped]
    if miss: err(f"{path.name}: items never mapped: {miss}")

codec = (CODEC / "MidiSurface.luacodec").read_text()
if not balanced(codec): err("MidiSurface.luacodec: unbalanced")
for model in MODELS:
    if f'model = "{model}"' not in codec or f'source = "{model}.lua"' not in codec: err(f"luacodec: model/source for {model}")

luac = shutil.which("luac") or shutil.which("luac5.4") or shutil.which("luac5.3")
if luac:
    for f in sorted(CODEC.glob("*.lua")):
        r = subprocess.run([luac, "-p", str(f)], capture_output=True, text=True)
        if r.returncode: err(f"luac -p {f.name}: {r.stderr.strip()}")
else:
    print("lua syntax not checked (no luac on PATH)")

if errors:
    print("FAIL"); [print(" -", e) for e in errors]; sys.exit(1)
print("OK: %d + %d CCs (%d items), maps, scopes, lua blocks balanced"
      % (len(REASON), len(MIXER), sum(len(v) for v in items_of.values())))
