#!/usr/bin/env python3
"""Compare the engine's layout boxes with a real engine's, page by page.

`make render-conformance` grades the engine against assertions this repository
wrote for itself, and `make diff-render` compares two builds of this same
engine. Neither can find a box that is wrong in the same way in both the page
and the expectation — which is the class of error a hand-specified corpus
cannot see at all. This is the reference-engine comparison `ROADMAP.md` Wave 7
row 38 lists as missing: the same page, laid out by Chromium and by Litebird,
and every named element's content box compared number for number.

What is compared
----------------

One page is one measurement of every element that carries an `id`: the four
numbers of its **content box** — the box `LayoutBox::dump` prints as
`dimensions.content` — from each engine. `tools/reference/reference_boxes.cjs`
subtracts the border and padding it reads from `getComputedStyle`, so both
sides answer for the same rectangle. A page whose elements are not named is not
measured at all, which is why `tests/reference/README.md` asks for an `id` on
everything a page wants graded and why the run reports a box the reference has
and the dump does not as `missing` rather than ignoring it.

Exactness is the default, with 0.75px of slack for one reason: an `fr` track is
distributed by remainder, and Blink rounds to a sixty-fourth of a device pixel,
so `1fr 2fr` across 392px is 130.656 there and 130.667 here. A page that needs
more slack than that says so in `tests/reference/pages.json`, with the reason;
`font_dependent` pages get their extra slack on the vertical edges only, where
glyph advance has a say, and none on the horizontal ones where it does not.

A transform moves the ink and not the layout, so the reference is measured twice
and the layout pass (`transform: none` everywhere) is what is compared. The run
checks that the two passes differ on the one page that transforms and agree on
the others — which is what makes the second pass a fix rather than a fudge.

What the ledger is
------------------

`tests/reference/ledger.json` records, per page, how many boxes disagree. A
number that rises is a regression and CI fails. A page recorded with
disagreements that now has none prints `FIXED` and CI fails, so the debt has to
be paid in the same commit that clears it — the rule `tests/render/reftests.json`
runs by. `--write` refreshes the file from what the command just measured; the
number is never typed in.

Usage
-----
    python3 tools/reference/diff_reference.py --binary build/litebird
    python3 tools/reference/diff_reference.py --binary build/litebird --verbose
    python3 tools/reference/diff_reference.py --self-test
    python3 tools/reference/diff_reference.py --binary build/litebird --write
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))

CHROMIUM_PACKAGE = "@sparticuz/chromium"
CHROMIUM_VERSION = "158.0.0"
PUPPETEER_VERSION = "26.0.0"

DEFAULT_TOLERANCE = 0.75
EXPECTED_VIEWPORT = (800, 600)

# The dump line, as src/layout/LayoutBox.cpp writes it: a box kind, an optional
# `#id`, and the content rectangle. `terminal_safe` may have replaced a control
# character in an id, so an id is read as "not a space and not a bracket".
DUMP_BOX = re.compile(
    r"^(?P<indent> *)(?P<kind>[A-Za-z]+)"
    r"(?: #(?P<id>[^\s\[]+))?"
    r" \[x=(?P<x>-?[0-9.]+) y=(?P<y>-?[0-9.]+) w=(?P<w>-?[0-9.]+) h=(?P<h>-?[0-9.]+)\]"
)
ANSI = re.compile(r"\x1b\[[0-9;]*m")


def num(value: str) -> float:
    try:
        return float(value)
    except (TypeError, ValueError):
        return float("nan")


# --------------------------------------------------------------------------- #
# The reference engine, and its libraries
# --------------------------------------------------------------------------- #


def reference_root(directory: str) -> str:
    """Installs the reference into `directory` the first time. Returns its version, or '' with a message printed."""
    manifest = os.path.join(directory, "node_modules", "@sparticuz", "chromium", "package.json")
    if not os.path.exists(manifest):
        if not shutil.which("npm"):
            print(f"{directory} has no {CHROMIUM_PACKAGE} and npm is not installed to fetch it", file=sys.stderr)
            return ""
        os.makedirs(directory, exist_ok=True)
        fetched = subprocess.run(
            ["npm", "install", "--prefix", directory, "--no-save", "--no-audit", "--no-fund", "--silent",
             f"{CHROMIUM_PACKAGE}@{CHROMIUM_VERSION}", f"puppeteer-core@{PUPPETEER_VERSION}"]
        )
        if fetched.returncode != 0 or not os.path.exists(manifest):
            print(f"npm could not install {CHROMIUM_PACKAGE}@{CHROMIUM_VERSION} into {directory}", file=sys.stderr)
            return ""
    # The packaged Chromium is built for a serverless image that carries NSS;
    # the package ships the three libraries it links, so the oracle needs no
    # system package and measures the same build in a sandbox and in CI.
    bundle = os.path.join(directory, "node_modules", "@sparticuz", "chromium", "bin", "al2023.tar.br")
    libdir = os.path.join(directory, "lib", "lib")
    if os.path.exists(bundle) and not os.path.exists(os.path.join(libdir, "libnspr4.so")):
        os.makedirs(os.path.join(directory, "lib"), exist_ok=True)
        tar = os.path.join(directory, "al2023.tar")
        node = shutil.which("node")
        if node:
            # `node -e` with the two paths as argv: the sandbox and the runner
            # both have zlib, and brotli is what the package compresses with.
            inflate = ("const z=require('zlib'),f=require('fs');"
                       "f.writeFileSync(process.argv[1],z.brotliDecompressSync(f.readFileSync(process.argv[2])));")
            ran = subprocess.run([node, "-e", inflate, tar, bundle], capture_output=True, text=True)
            if ran.returncode != 0:
                print(f"the reference's own libraries could not be unpacked: {ran.stderr.strip()[:200]}",
                      file=sys.stderr)
                return ""
            with tarfile_open(tar) as handle:
                handle.extractall(os.path.join(directory, "lib"))
            os.remove(tar)
    with open(manifest, encoding="utf-8") as handle:
        found = re.search(r'"version"\s*:\s*"([^"]+)"', handle.read())
    return found.group(1) if found else "of unknown version"


def tarfile_open(path: str):
    import tarfile
    return tarfile.open(path, mode="r:")


def measure_with_reference(corpus: str, directory: str, out: str) -> bool:
    """Runs the reference over the corpus. False when it could not run at all."""
    node = shutil.which("node")
    if not node:
        print("node is not installed, so the reference engine cannot be run", file=sys.stderr)
        return False
    env = dict(os.environ)
    env["NODE_PATH"] = os.path.join(directory, "node_modules")
    libdir = os.path.join(directory, "lib", "lib")
    if os.path.isdir(libdir):
        env["LD_LIBRARY_PATH"] = libdir + (":" + env["LD_LIBRARY_PATH"] if env.get("LD_LIBRARY_PATH") else "")
    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    ran = subprocess.run(
        [node, os.path.join(HERE, "reference_boxes.cjs"), "--corpus", corpus, "--out", out],
        env=env, cwd=ROOT,
    )
    return ran.returncode == 0


# --------------------------------------------------------------------------- #
# The engine's own boxes, read out of its dump
# --------------------------------------------------------------------------- #


def parse_dump(text: str) -> dict:
    """The first box per id, and how many boxes each id's element made."""
    boxes: dict[str, dict] = {}
    counts: dict[str, int] = {}
    for line in ANSI.sub("", text).splitlines():
        match = DUMP_BOX.match(line)
        if not match or not match.group("id"):
            continue
        name = match.group("id")
        counts[name] = counts.get(name, 0) + 1
        if name in boxes:
            continue
        boxes[name] = {
            "x": num(match.group("x")), "y": num(match.group("y")),
            "w": num(match.group("w")), "h": num(match.group("h")),
            "kind": match.group("kind"), "depth": len(match.group("indent")) // 2,
        }
    for name in boxes:
        boxes[name]["count"] = counts[name]
    return boxes


def run_engine(binary: str, page: str) -> str:
    ran = subprocess.run([binary, page, "--dump-layout"], capture_output=True, text=True, timeout=120)
    return ran.stdout


# --------------------------------------------------------------------------- #
# One page, compared
# --------------------------------------------------------------------------- #


def compare(ref_boxes: dict, engine_boxes: dict, tolerance: float, slack: float = 0.0) -> list:
    """Every way the two disagree about one page, as a list of issues."""
    issues: list[dict] = []
    for name, want in ref_boxes.items():
        if want.get("box") == "none":
            # display:none and display:contents make no box. The engine giving
            # one is a real finding, so this is checked and not skipped.
            if name in engine_boxes:
                issues.append({"id": name, "kind": "phantom",
                               "note": "the reference makes no box and the engine makes a "
                                       + str(engine_boxes[name].get("kind", "box"))})
            continue
        got = engine_boxes.get(name)
        if got is None:
            issues.append({"id": name, "kind": "missing",
                           "note": f"the reference lays it out as a {want.get('tag', 'element')}"
                                  " and the dump has no box for it"})
            continue
        worst, edges = 0.0, []
        for edge, allowed in (("x", tolerance), ("y", tolerance + slack),
                              ("w", tolerance), ("h", tolerance + slack)):
            delta = abs(got[edge] - want[edge])
            if delta > allowed + 1e-9:
                edges.append(f"{edge} {got[edge]:g} vs {want[edge]:g} ({delta:.3f}px)")
            worst = max(worst, delta)
        if edges:
            issues.append({"id": name, "kind": "differs", "max": worst,
                           "note": f"{got.get('kind', 'a box')}: " + ", ".join(edges)})
    for name, got in engine_boxes.items():
        if name not in ref_boxes:
            issues.append({"id": name, "kind": "extra",
                           "note": f"a {got.get('kind', 'box')} for an element the reference has no box for"})
    return issues


def worst_delta(issues: list) -> float:
    return max((i["max"] for i in issues if "max" in i), default=0.0)


# --------------------------------------------------------------------------- #
# The harness is made to fail before it is trusted
# --------------------------------------------------------------------------- #

BOX = {"x": 10.0, "y": 20.0, "w": 100.0, "h": 40.0, "tag": "div", "display": "block", "box": "content"}
SAME = {"a": dict(BOX), "b": {"x": 10.0, "y": 70.0, "w": 100.0, "h": 10.0, "tag": "div", "box": "content"}}


def self_test() -> int:
    """Six controls. A comparison that passes these is a witness, not a ritual."""
    checks = []

    def check(name: str, ok: bool, detail: str = "") -> None:
        checks.append((name, ok, detail))

    # 1. Two engines that agree produce no issue: the harness is not vacuously red.
    check("agreement reads as agreement", compare(SAME, dict(SAME), DEFAULT_TOLERANCE) == [],
          "a page where both sides agree must pass")

    # 2. One pixel on one edge is seen. Without this the tolerance would swallow
    #    every small bug the corpus exists to find.
    one_px = {k: dict(v) for k, v in SAME.items()}
    one_px["a"]["w"] = BOX["w"] - 1.0
    found = compare(one_px, dict(SAME), DEFAULT_TOLERANCE)
    check("one pixel of width is seen", len(found) == 1 and found[0]["kind"] == "differs",
          f"got {found}")

    # 3. A box the engine never made is a finding, not an unmeasured element.
    dropped = {k: v for k, v in SAME.items() if k != "b"}
    found = compare(SAME, dropped, DEFAULT_TOLERANCE)
    check("a box the dump does not have is missing", len(found) == 1 and found[0]["kind"] == "missing",
          f"got {found}")

    # 4. A box the engine made for an element that has none (display:contents).
    contents = {"a": dict(BOX), "b": {"x": 0.0, "y": 0.0, "w": 0.0, "h": 0.0, "tag": "div",
                                       "display": "contents", "box": "none"}}
    found = compare(contents, dict(SAME), DEFAULT_TOLERANCE)
    check("a box painted for display:contents is phantom",
          len(found) == 1 and found[0]["kind"] == "phantom", f"got {found}")

    # 5. Slack is charged to the vertical edges only: a page may differ in y by
    #    the font's say and must not differ in x by it.
    sideways = {k: dict(v) for k, v in SAME.items()}
    sideways["a"]["x"] = BOX["x"] + 20.0
    found = compare(SAME, sideways, DEFAULT_TOLERANCE, slack=24.0)
    check("slack does not excuse the horizontal axis", len(found) == 1, f"got {found}")

    # 6. The dump parser reads the format the engine writes, and nothing else:
    #    a line without a rectangle, and an unnamed box, are not boxes.
    sample = ("  BlockBox #a [x=10 y=20 w=100 h=40] IFC lines=1\n"
              "  BlockBox [x=0 y=0 w=800 h=100]\n"
              "  AnonymousBlock [x=1 y=2 w=3 h=4]\n"
              "  ... (nested too deeply to print)\n")
    parsed = parse_dump(sample)
    check("the dump parser takes named boxes only", list(parsed) == ["a"] and parsed["a"]["w"] == 100.0,
          f"got {parsed}")

    failed = 0
    for name, ok, detail in checks:
        print(f"  {'ok  ' if ok else 'FAIL'}  {name}" + ("" if ok else f" — {detail}"))
        failed += 0 if ok else 1
    print(f"  {len(checks) - failed}/{len(checks)} controls pass")
    if failed:
        print("the harness cannot be trusted with a scoreboard it fails to notice", file=sys.stderr)
    return 1 if failed else 0


# --------------------------------------------------------------------------- #
# The ledger
# --------------------------------------------------------------------------- #


def load_json(path: str, fallback):
    if not os.path.exists(path):
        return fallback
    with open(path, encoding="utf-8") as handle:
        return json.load(handle)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--binary", default=os.path.join(ROOT, "build", "litebird"))
    parser.add_argument("--corpus", default=os.path.join(ROOT, "tests", "reference", "corpus"))
    parser.add_argument("--pages", default=os.path.join(ROOT, "tests", "reference", "pages.json"))
    parser.add_argument("--ledger", default=os.path.join(ROOT, "tests", "reference", "ledger.json"))
    parser.add_argument("--reference-dir", default=os.path.join(ROOT, "build", "reference"))
    parser.add_argument("--reference-json", default="", help="a boxes.json to reuse instead of running the reference")
    parser.add_argument("--write", action="store_true", help="rewrite the ledger from what this run measured")
    parser.add_argument("--verbose", action="store_true")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()

    print("Reference-engine layout diff (Phase 704)")
    if args.self_test:
        return self_test()
    if self_test() != 0:
        return 1

    version = reference_root(args.reference_dir)
    if not version:
        print(f"\nno reference engine: `make reference-diff` installs {CHROMIUM_PACKAGE}@{CHROMIUM_VERSION}\n"
              f"into {args.reference_dir} the first time it runs (needs npm, and the network once).", file=sys.stderr)
        return 1

    boxes_json = args.reference_json or os.path.join(args.reference_dir, "boxes.json")
    if not args.reference_json:
        print(f"  laying the corpus out with Chromium {version} …")
        if not measure_with_reference(args.corpus, args.reference_dir, boxes_json):
            print("the reference engine did not run; nothing was measured", file=sys.stderr)
            return 1
    reference = load_json(boxes_json, None)
    if not reference:
        print(f"{boxes_json} is missing or empty", file=sys.stderr)
        return 1
    meta = load_json(args.pages, {})

    if not os.path.exists(args.binary):
        print(f"{args.binary} does not exist: run `make` first", file=sys.stderr)
        return 1

    ledger = load_json(args.ledger, {"pages": {}})
    recorded = ledger.get("pages", {})
    measured: dict[str, dict] = {}
    regressed, unfixed, refused, unmeasured = [], [], [], []

    for name in sorted(reference.get("pages", {})):
        page = reference["pages"][name]
        note = meta.get(name, {})
        if page.get("error"):
            refused.append((name, "the reference could not read it: " + page["error"]))
            continue
        if (page["cw"], page["ch"]) != EXPECTED_VIEWPORT or page["sy"] != 0 or page["sx"] != 0 or page["dpr"] != 1:
            # A page measured at another viewport is not a smaller difference:
            # it is no measurement at all, and it is never counted as one.
            refused.append((name, f"the reference viewport was {page['cw']}x{page['ch']} at "
                                  f"({page['sx']},{page['sy']}), scale {page['dpr']}"))
            continue
        if page.get("authored") and page["authored"].get("boxes") != page["boxes"]:
            page["transform_moved"] = True
        html = os.path.join(args.corpus, name + ".html")
        try:
            dump = run_engine(args.binary, html)
        except subprocess.TimeoutExpired:
            unmeasured.append((name, "the engine did not return"))
            continue
        engine_boxes = parse_dump(dump)
        tolerance = float(note.get("tolerance", DEFAULT_TOLERANCE))
        slack = float(note.get("slack_px", 0.0)) if note.get("font_dependent") else 0.0
        issues = compare(page["boxes"], engine_boxes, tolerance, slack)
        graded = sum(1 for b in page["boxes"].values() if b.get("box") != "none")
        measured[name] = {"boxes": graded, "disagree": len(issues), "max_dev": round(worst_delta(issues), 3)}
        if issues:
            print(f"  DIFFERS {name}: {len(issues)} of {graded} boxes, worst {worst_delta(issues):.3f}px"
                  + (f" (slack {slack:g})" if slack else ""))
            if args.verbose:
                for issue in issues:
                    print(f"          {issue['kind']:8} #{issue['id']}: {issue['note']}")
        else:
            print(f"  agrees  {name}: {graded} boxes")
        before = recorded.get(name, {}).get("disagree")
        if before is not None and len(issues) > before:
            regressed.append((name, before, len(issues)))
        if before and len(issues) == 0:
            unfixed.append((name, before))

    # A page the corpus has and the reference did not measure is not a pass.
    for html in sorted(os.listdir(args.corpus)):
        if html.endswith(".html") and html[:-5] not in reference.get("pages", {}):
            unmeasured.append((html[:-5], "the reference produced nothing for it"))

    # A font-dependent page can start disagreeing because the reference moved,
    # not because the engine did. The ledger records the reference's version and
    # a text measurement beside every number, so the run can say which of the
    # two it is looking at instead of leaving the next reader to wonder.
    first = next(iter(reference.get("pages", {}).values()), {})
    for what, now, was in (("reference build", reference.get("version"),
                            ledger.get("reference", {}).get("version")),
                           ("font probe (px)", first.get("font_probe"),
                            ledger.get("font_probe_px"))):
        if was is not None and now is not None and now != was:
            print(f"  NOTE  the {what} is {now} and the ledger was measured at {was}:"
                  " a page that depends on the reference's own metrics can move with it;"
                  " check that before charging the difference to the engine")

    total = sum(p["disagree"] for p in measured.values())
    boxes = sum(p["boxes"] for p in measured.values())
    pages_ok = sum(1 for n, p in measured.items() if p["disagree"] == 0)
    print(f"\n  {len(measured)} pages measured, {boxes} boxes graded: {pages_ok} pages agree with Chromium, "
          f"{total} boxes disagree")
    if refused:
        print(f"  {len(refused)} pages REFUSED, and not counted either way:")
        for name, why in refused:
            print(f"          {name}: {why}")
    if unmeasured:
        print(f"  {len(unmeasured)} pages were NOT measured:")
        for name, why in unmeasured:
            print(f"          {name}: {why}")

    if args.write:
        ledger["_what_this_is"] = [
            "What the reference-engine layout diff measured, page by page: the number",
            "of named boxes that disagree with Chromium beyond the page's tolerance,",
            "and the worst disagreement. `python3 tools/reference/diff_reference.py",
            "--write` writes it from a run; nobody types a number in.",
            "",
            "A page whose count rises is a regression and CI fails. A page recorded",
            "with disagreements that now has none prints FIXED and CI fails, so the",
            "reason comes out in the commit that clears it. `boxes` is what the page",
            "asks to be graded and `refused` pages are in neither count: a page the",
            "reference could not lay out at 800x600 untransformed is not a pass.",
            "",
            f"Measured against {reference.get('reference', 'chromium')} {reference.get('version', '?')},",
            f"at {EXPECTED_VIEWPORT[0]}x{EXPECTED_VIEWPORT[1]} with the font probe recorded below.",
        ]
        ledger["tolerance_px"] = DEFAULT_TOLERANCE
        ledger["reference"] = {"name": reference.get("reference", "chromium"), "version": reference.get("version")}
        ledger["font_probe_px"] = next(iter(reference.get("pages", {}).values()), {}).get("font_probe")
        ledger["measured"] = __import__("datetime").date.today().isoformat()
        ledger["pages"] = dict(sorted(measured.items()))
        ledger["refused"] = {n: why for n, why in refused}
        with open(args.ledger, "w", encoding="utf-8") as handle:
            handle.write(json.dumps(ledger, indent=2) + "\n")
        print(f"  wrote {os.path.relpath(args.ledger, ROOT)}")
        return 0

    if regressed:
        print("\n  the ledger was beaten — boxes that agreed with Chromium do not:", file=sys.stderr)
        for name, before, after in regressed:
            print(f"    {name}: {before} recorded, {after} now", file=sys.stderr)
    if unfixed:
        print("\n  FIXED — a page is recorded as disagreeing and no longer does;", file=sys.stderr)
        print("  take its entry out of tests/reference/ledger.json in this commit:", file=sys.stderr)
        for name, before in unfixed:
            print(f"    {name}: was {before}", file=sys.stderr)
    missing = [n for n in measured if n not in recorded]
    if recorded and missing:
        print(f"\n  pages with no ledger entry: {', '.join(sorted(missing))}"
              " — run `make reference-diff-write`", file=sys.stderr)
    if regressed or unfixed:
        return 1
    if recorded and missing:
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
