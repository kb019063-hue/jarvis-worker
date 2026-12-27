#!/usr/bin/env python3
"""CSS Fonts 4 §6.2's synthesis, graded against the reference engine.

    make verify-caps-synthesis                  # ask Chromium 158 and compare
    python3 tools/shaping/caps_synthesis.py --self-test   # the model alone

Phase 1349 made `font-variant-caps` ask a face for `smcp`/`c2sc`/`pcap`/
`c2pc`/`unic`/`titl`. A face that has none of them is the case this file is
about: a browser does not leave the page as it was, it draws small capitals it
builds itself, and Phase 1395 does what Chromium 158 does. The rule was read off
the browser, not guessed, and this is the reading:

    a synthesised capital is drawn at round(0.7 * font-size) whole pixels, is the
    *uppercase* glyph of the character, and carries that glyph's advance at that
    size; an `all-` value scales every other character as well (digits,
    punctuation, the space), `unicase` scales everything but the lowercase, and
    `titling-caps` synthesises nothing.

`tests/font/1395-nocaps.ttf` is the face: Ahem's square with an advance of its
own per glyph and no `GSUB` at all. So the three questions -- which glyph, at
what size, and how wide -- are numbers, and the reference engine answers them.

`--self-test` compares the model against the numbers Chromium gave on the day it
was measured (`CHROMIUM` below), with a control that a wrong scale is caught: a
model that drew at 0.8 em, or kept the lowercase glyph, must disagree.
"""

import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
FIXTURE = ROOT / "tests/font/1395-nocaps.ttf"
MANIFEST = ROOT / "tests/font/1395-nocaps-manifest.json"

FAMILY = "NoCaps1395"

# The reference's own numbers, read with `tools/reference/reference_boxes.cjs`
# on Chromium 158.0.8127.0 (see Phase 1395's finding): content-box widths of an
# inline-block span, 3 decimals. Chromium lays text out in LayoutUnit (1/64 px)
# and this engine in floats, so a run may differ by 1/64 per glyph -- every case
# below is inside that and the comparison below allows it.
CHROMIUM = {
    ("abf", 20, "normal"): 24.0,
    ("abf", 20, "small-caps"): 37.813,
    ("abf", 20, "all-small-caps"): 37.813,
    ("abf", 20, "petite-caps"): 37.813,
    ("abf", 20, "all-petite-caps"): 37.813,
    ("abf", 20, "unicase"): 24.0,
    ("ABF", 20, "normal"): 54.0,
    ("ABF", 20, "small-caps"): 54.0,
    ("ABF", 20, "all-small-caps"): 37.813,
    ("ABF", 20, "all-petite-caps"): 37.813,
    ("ABF", 20, "titling-caps"): 54.0,
    ("aA1-", 20, "normal"): 45.0,
    ("aA1-", 20, "small-caps"): 51.0,
    ("aA1-", 20, "all-small-caps"): 39.906,
    ("aA1-", 20, "unicase"): 33.906,
    ("a b", 20, "small-caps"): 35.203,
    ("a b", 20, "all-small-caps"): 32.203,
    ("abf", 21, "small-caps"): 40.516,
    ("abf", 40, "all-small-caps"): 75.609,
}

# The six keywords as CSS Fonts 4 §6.2's two features each: the lowercase half
# and the capital half. `unicase` has one feature and no capital substitution.
FEATURES = {
    "normal": (),
    "small-caps": ("smcp",),
    "all-small-caps": ("smcp", "c2sc"),
    "petite-caps": ("pcap",),
    "all-petite-caps": ("pcap", "c2pc"),
    "unicase": ("unic",),
    "titling-caps": ("titl",),
}

SCALE = 0.7
LAYOUT_UNIT = 1.0 / 64.0


def advances():
    manifest = json.loads(MANIFEST.read_text())
    entry = manifest["fonts"][FIXTURE.name]
    return {char: data["advance"] for char, data in entry["advances"].items()}


def uppercase(char):
    upper = char.upper()
    return upper if len(upper) == 1 else char


def is_lower(char):
    return uppercase(char) != char


def model(text, size, value, adv, scale=SCALE):
    """What the rule above says the run is, in px."""
    features = FEATURES[value]
    small = "smcp" in features or "pcap" in features
    all_of_them = "c2sc" in features or "c2pc" in features
    unicase = "unic" in features
    if not (small or all_of_them or unicase):
        return sum(adv[ch] * size / 1000.0 for ch in text)
    synth_px = round(scale * size)
    total = 0.0
    for ch in text:
        scaled = (is_lower(ch) and small) or (not is_lower(ch) and (all_of_them or unicase))
        glyph = uppercase(ch) if (is_lower(ch) and small) else ch
        total += adv[glyph] * (synth_px if scaled else size) / 1000.0
    return total


def tolerance(text):
    return LAYOUT_UNIT * len(text) + 1e-3


def check_model():
    """The model against Chromium's numbers, and the two controls that prove it can fail."""
    adv = advances()
    rows, failures = [], 0
    for (text, size, value), reference in sorted(CHROMIUM.items()):
        ours = model(text, size, value, adv)
        ok = abs(ours - reference) <= tolerance(text)
        rows.append((text, size, value, reference, ours, ok))
        failures += 0 if ok else 1
    controls = []
    # A model that drew the capital at 0.8 em is not this one.
    wrong_scale = model("abf", 20, "small-caps", adv, scale=0.8)
    controls.append(("0.8 em", wrong_scale, abs(wrong_scale - CHROMIUM[("abf", 20, "small-caps")]) >
                     tolerance("abf")))
    # A model that kept the lowercase glyph is not this one either.
    kept_lower = adv["a"] * round(SCALE * 20) / 1000.0
    controls.append(("kept the lowercase glyph",
                     kept_lower, abs(kept_lower - CHROMIUM[("a b", 20, "small-caps")]) > tolerance("a b")))
    # And a model that scaled the capital under plain `small-caps` is not it.
    scaled_capital = adv["A"] * round(SCALE * 20) / 1000.0
    controls.append(("scaled a capital under small-caps", scaled_capital,
                     abs(scaled_capital - CHROMIUM[("ABF", 20, "small-caps")] / 3.0) > 0.001))
    return rows, failures, controls


def self_test():
    rows, failures, controls = check_model()
    print(f"{'text':8}{'size':>5}  {'value':16}{'Chromium':>10}{'model':>10}  agree")
    for text, size, value, reference, ours, ok in rows:
        print(f"{text:8}{size:>5}  {value:16}{reference:>10.3f}{ours:>10.3f}  {'yes' if ok else 'NO'}")
    bad = [name for name, _, rejected in controls if not rejected]
    for name, value, rejected in controls:
        print(f"control {name}: model {value:.3f} -- {'refused, as it must' if rejected else 'ACCEPTED'}")
    print(f"{len(rows)} case(s), {failures} disagreement(s), "
          f"{len(controls) - len(bad)}/{len(controls)} control(s)")
    if failures or bad:
        print("the model does not describe what the reference does", file=sys.stderr)
        return 1
    return 0


def page(rows):
    body = "\n".join(
        f'<div><span id="c{i}" style="font-size:{size}px;font-variant-caps:{value}">{text}</span></div>'
        for i, (text, size, value) in enumerate(rows))
    return f"""<!doctype html><html><head><meta charset="utf-8"><style>
@font-face {{ font-family: {FAMILY}; src: url({FIXTURE.name}) format("truetype"); }}
body {{ margin: 0; font-family: {FAMILY}; }}
span {{ display: inline-block; white-space: pre; }}
</style></head><body>
{body}
</body></html>
"""


def probe():
    sys.path.insert(0, str(ROOT / "tools/reference"))
    import diff_reference  # noqa: E402  (the harness that owns the pinned Chromium)

    directory = str(ROOT / "build/reference")
    version = diff_reference.reference_root(directory)
    if not version:
        print("the reference engine is not available", file=sys.stderr)
        return 2
    cases = sorted(CHROMIUM.keys())
    with tempfile.TemporaryDirectory() as tmp:
        shutil.copy(FIXTURE, Path(tmp) / FIXTURE.name)
        (Path(tmp) / "caps-synthesis.html").write_text(page(cases))
        out = Path(tmp) / "boxes.json"
        env = dict(os.environ)
        env["NODE_PATH"] = str(Path(directory) / "node_modules")
        libdir = Path(directory) / "lib" / "lib"
        if libdir.is_dir():
            env["LD_LIBRARY_PATH"] = str(libdir) + (
                ":" + env["LD_LIBRARY_PATH"] if env.get("LD_LIBRARY_PATH") else "")
        ran = subprocess.run(
            [shutil.which("node") or "node", str(ROOT / "tools/reference/reference_boxes.cjs"),
             "--corpus", tmp, "--out", str(out)],
            env=env, cwd=str(ROOT), capture_output=True, text=True)
        if ran.returncode != 0:
            print(ran.stderr.strip()[-400:], file=sys.stderr)
            print("the reference engine could not read the page", file=sys.stderr)
            return 2
        boxes = json.loads(out.read_text())["pages"]["caps-synthesis"]
        if "error" in boxes:
            print(boxes["error"], file=sys.stderr)
            return 2
        adv = advances()
        print(f"{'text':8}{'size':>5}  {'value':16}{'Chromium':>10}{'model':>10}{'engine?':>9}  agree")
        failures = 0
        for i, (text, size, value) in enumerate(cases):
            measured = boxes["boxes"][f"c{i}"]["w"]
            ours = model(text, size, value, adv)
            ok = abs(measured - ours) <= tolerance(text)
            failures += 0 if ok else 1
            what = "synthesis" if ours != sum(adv[c] * size / 1000.0 for c in text) else "none"
            print(f"{text:8}{size:>5}  {value:16}{measured:>10.3f}{ours:>10.3f}{what:>11}"
                  f"  {'yes' if ok else 'NO'}")
        print(f"{len(cases)} case(s) against Chromium {version}, {failures} disagreement(s)")
        return 0 if failures == 0 else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-test", action="store_true",
                        help="compare the model with the recorded Chromium numbers, no browser")
    args = parser.parse_args()
    return self_test() if args.self_test else probe()


if __name__ == "__main__":
    sys.exit(main())
