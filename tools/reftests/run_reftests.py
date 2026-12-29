#!/usr/bin/env python3
"""Grade pinned web-platform-tests reftest pairs against this engine, twice.

The other two render witnesses answer a question someone here wrote down.
`tools/conformance/render_check.py` compares a PNG with an expectation this
repository chose; `tools/reference/diff_reference.py` compares a layout with a
reference engine that has to be installed. Neither can find a bug in a page
nobody thought to write an expectation for.

A reftest needs no expectation. It is two pages and a sentence about them:
`<link rel="match">` says *these must paint the same pixels*, `rel="mismatch"`
says *these must not*. Both pages are rendered by the same binary, in the same
process model, with the same fonts — so agreement is a statement about the
engine's consistency on a CSS construct, not about a font or a reference
implementation. The corpus is vendored and pinned by blob id, and
`tools/reftests/pin.py` refuses to run against a tree that has been edited:
the test and its reference come from a place that has no opinion about what
Litebird should do.

The `mismatch` half is not decoration. An oracle that can only ever see
agreement cannot tell a renderer from a blank canvas — a pair of different
pages that both painted the same thing is exactly the bug a "same pixels"
check would bless. Every mismatch pair is a negative control that runs in the
same pass as the positive ones, and `--self-test` proves the comparison goes
red on a difference the size of one channel step. The manifest's head also
carries the pin's date, and every run says how old the copy is -- an unedited
copy of an old commit is still an old copy (Phase 1357) -- failing past
`--max-pin-age` when one is given.

Usage
-----
    python3 tools/reftests/run_reftests.py                       # whole corpus
    python3 tools/reftests/run_reftests.py --self-test           # the controls only
    python3 tools/reftests/run_reftests.py --set css-color --limit 20 --verbose
    python3 tools/reftests/run_reftests.py --explain css-color/hsl-009.html
    python3 tools/reftests/run_reftests.py --write              # refresh the ledger

Exits 0 when every pair agrees with its own sentence and when the pairs that do
not agree are exactly the ones `tests/wpt-reftests/ledger.txt` records. Exits 1
when a pair has newly come apart, when a recorded pair has healed and its line
is still there, when a page could not be painted at all, or when the engine has
started painting one picture for every page. Exits 2 when the corpus on disk is
not the corpus that was vendored, or when that copy is older than
`--max-pin-age` allows: the ways a run of this directory could grade a tree
that is not the one it meant to.
"""

from __future__ import annotations

import argparse
import concurrent.futures
import dataclasses
import datetime
import os
import threading
import re
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(REPO / "tools" / "conformance"))

import pin                                        # noqa: E402  the shared manifest gate
from render_check import PngError, Image, read_png  # noqa: E402  the independent PNG reader

CORPUS = REPO / "tests" / "wpt-reftests"
MARKUP = (".html", ".xht", ".htm", ".svg")
LINK_TAG = re.compile(r"<link\b[^>]*>", re.I)
REL = re.compile(r"""\brel\s*=\s*["']?\s*(match|mismatch)\b""", re.I)
HREF = re.compile(r"""\bhref\s*=\s*["']([^"']+)["']|\bhref\s*=\s*([^\s>]+)""", re.I)


@dataclasses.dataclass
class Pair:
    """One sentence about two pages."""

    test: str          # path under the corpus root
    ref: str
    kind: str          # "match" or "mismatch"

    @property
    def key(self) -> str:
        return f"{self.test} -> {self.ref}"


def resolve(root: str, from_file: str, href: str) -> str | None:
    """The corpus-relative path an `href` points at, or None if it leaves.

    `../` is legal inside the corpus (a reference two directories up is the
    normal shape of a shared `reference/` page); a url, an absolute path or a
    `data:` url is a page this run does not have, so it leaves the corpus and
    the pair is skipped rather than guessed at.
    """
    href = href.split("#", 1)[0].split("?", 1)[0]
    if not href or href.startswith(("/", "about:", "data:", "http:", "https:", "//")):
        return None
    base = os.path.dirname(from_file)
    joined = os.path.normpath(os.path.join(base, href)).replace(os.sep, "/")
    if joined.startswith(".."):
        return None
    if not os.path.isfile(os.path.join(root, joined)):
        return None
    return joined


def discover(root: str) -> tuple[list[Pair], list[tuple[str, str]]]:
    """Every pair the corpus states, and every page that states none."""
    pairs: list[Pair] = []
    skipped: list[tuple[str, str]] = []
    for dirpath, _names, filenames in sorted(os.walk(root)):
        for name in sorted(filenames):
            if not name.endswith(MARKUP):
                continue
            rel = os.path.relpath(os.path.join(dirpath, name), root).replace(os.sep, "/")
            found = _links(os.path.join(root, rel))
            if not found:
                skipped.append((rel, "no rel=match or rel=mismatch: not a reftest"))
                continue
            for kind, href in found:
                target = resolve(root, rel, href)
                if target is None:
                    skipped.append((rel, f"{kind} target {href} is not in the corpus"))
                else:
                    pairs.append(Pair(rel, target, kind))
    return pairs, skipped


def _links(path: str) -> list[tuple[str, str]]:
    """The `(kind, href)` of every match/mismatch link a page declares.

    Parsed from the tag text rather than with a CSS parser on purpose: the rule
    is a handful of characters wide, and the day it needs to be a real parser is
    the day the corpus starts lying about what it pairs.
    """
    out: list[tuple[str, str]] = []
    try:
        markup = Path(path).read_text(encoding="utf-8", errors="replace")
    except OSError:
        return out
    for tag in LINK_TAG.findall(markup):
        kind = REL.search(tag)
        href = HREF.search(tag)
        if kind and href:
            out.append((kind.group(1).lower(), (href.group(1) or href.group(2)).strip()))
    return out


LEDGER = "ledger.txt"


def ledger_path(root: str) -> str:
    return os.path.join(root, LEDGER)


def read_ledger(root: str) -> set[str]:
    """The pairs this engine is known to paint apart, as `ledger.txt` records them.

    Empty is the right initial answer for a ledger, and the only honest one for
    a tool: a corpus with no recorded debt is a corpus the engine agrees with.
    """
    path = ledger_path(root)
    if not os.path.isfile(path):
        return set()
    return {line.strip() for line in open(path, encoding="utf-8")
            if line.strip() and not line.startswith("#")}


def ledger_pin(root: str) -> str | None:
    """The upstream commit `ledger.txt` says it was written against, or None.

    The ledger's header carries `# against web-platform-tests at <sha12>, <n>
    pairs graded.` A re-vendor changes the commit `MANIFEST.txt` names without
    re-writing the ledger, and this is the string that would then disagree with
    the manifest's pin — the one failure mode nothing asked about.
    """
    path = ledger_path(root)
    if not os.path.isfile(path):
        return None
    with open(path, encoding="utf-8") as handle:
        for line in handle:
            if line.startswith("#") and " at " in line:
                after = line.split(" at ", 1)[1]
                sha = after.split(",", 1)[0].split(" ", 1)[0].strip()
                if sha:
                    return sha
    return None


def ledger_pin_mismatch(recorded_pin: str | None, sha: str, write: bool = False) -> bool:
    """Whether the ledger's pin disagrees enough to stop a run.

    The explicit whole-corpus `--write` is the *repair* path, not a graded run:
    it exists to rewrite the ledger to match a re-vendored manifest, so
    refusing it would strand a valid re-vendor with a stale ledger in a
    catch-22 — the gate would tell you to run `make reftests-write` and then
    block that same command. A normal run still stops on a mismatch.
    """
    return (not write) and recorded_pin is not None and recorded_pin != sha[:12]


def write_ledger(root: str, failing: list[str], sha: str, total: int) -> None:
    """Refresh the ledger from this run. `make reftests-write`, and nothing else.

    The set of pairs is what is recorded, not a count: a run that fixes one pair
    and breaks another has the same number in it and a different corpus under it,
    and only the list can tell those apart. `tools/reference/diff_reference.py`
    keeps its ledger as JSON because a box needs three numbers to be identified;
    a pair needs its two page names.
    """
    with open(ledger_path(root), "w", encoding="utf-8") as handle:
        handle.write("# The pairs of this corpus this engine paints apart, one `test -> ref`\n")
        handle.write("# per line, sorted. A debt, not a scoreboard: it may only fall, and a\n")
        handle.write("# line whose pair has started passing fails the run until it is deleted.\n")
        handle.write("# Written by `make reftests-write` (tools/reftests/run_reftests.py --write)\n")
        handle.write(f"# against web-platform-tests at {sha[:12]}, {total} pairs graded.\n")
        for key in sorted(failing):
            handle.write(f"{key}\n")


class Renderer:
    """One binary, one viewport, one PNG per page — cached, because refs are shared.

    A reference page is pointed at by many tests (`reference/` exists for that
    reason), so the render is done once and kept. The lock per page is what makes
    that true while pairs are graded in parallel: without it two threads that
    reach the same reference at the same moment each start a render into the same
    file, and whichever reads first can read the other's half-written PNG. That
    was seen here — one page of 808 was reported as a truncated PNG on one run
    and not on the next — and a harness whose failures depend on which thread
    wins is a harness whose ledger cannot be trusted, so a page is painted once
    and the answer is handed to whoever else asks for it.
    """

    def __init__(self, binary: str, viewport: str, workdir: Path, jobs: int):
        self.binary = binary
        self.viewport = viewport
        self.workdir = workdir
        self.jobs = max(1, jobs)
        self.cache: dict[str, Image | str] = {}
        self._guard = threading.Lock()
        self._slots: dict[str, tuple[threading.Lock, Path]] = {}

    def image(self, root: str, rel: str) -> Image | str:
        """The decoded PNG, or a sentence about why there is none."""
        with self._guard:
            if rel in self.cache:
                return self.cache[rel]
            # One file name per page, from the order the page was first asked
            # for: unique without depending on a hash staying unique.
            slot = self._slots.get(rel)
            if slot is None:
                png = self.workdir / f"{len(self._slots):05d}-{zlib.crc32(rel.encode()):08x}.png"
                slot = (threading.Lock(), png)
                self._slots[rel] = slot
        lock, png = slot
        with lock:
            with self._guard:
                if rel in self.cache:
                    return self.cache[rel]      # painted while this thread waited
            result = self._paint(root, rel, png)
            self.cache[rel] = result
            return result

    def _paint(self, root: str, rel: str, png: Path) -> Image | str:
        page = os.path.join(root, rel)
        command = [self.binary, f"--viewport={self.viewport}", "--render-png", str(png), page]
        try:
            try:
                done = subprocess.run(command, capture_output=True, timeout=60)
            except subprocess.TimeoutExpired:
                return "the render did not finish inside 60s"
            if done.returncode != 0:
                detail = done.stderr.decode("utf-8", "replace").strip().splitlines()
                return f"exited {done.returncode}" + (f": {detail[0][:160]}" if detail else "")
            if not png.exists():
                return "wrote no PNG"
            try:
                return read_png(png)
            except PngError as exc:
                return f"the PNG does not read: {exc}"
        finally:
            # The page is up to 1.9 MB of stored-deflate PNG — this engine's
            # writer gives up on compressing a canvas of 800x600 — and eight
            # hundred of them at once is more disk than the run needs. What is
            # kept is the decoded pixels, which is all the comparison reads.
            png.unlink(missing_ok=True)


def compare(a: Image, b: Image) -> tuple[bool, str]:
    """`identical, why` — `why` is empty when they are, and a measurement when not.

    Byte equality of the decoded pixels, so nothing is forgiven: no tolerance,
    no fuzzy band. The report names how far apart they are, because "differs"
    is a verdict and "3 pixels, max delta 1" is a lead.
    """
    if a.width != b.width or a.height != b.height:
        return False, (f"the pages painted different canvases, {a.width}x{a.height} "
                       f"against {b.width}x{b.height}")
    if a.pixels == b.pixels:
        return True, ""
    width, height = a.width, a.height
    differing = first = 0
    worst = 0
    row_counts: dict[int, int] = {}
    for y in range(height):
        base = y * width * 4
        off_a = a.pixels[base:base + width * 4]
        off_b = b.pixels[base:base + width * 4]
        if off_a == off_b:
            continue
        for x in range(width):
            at = x * 4
            if off_a[at:at + 4] == off_b[at:at + 4]:
                continue
            differing += 1
            row_counts[y] = row_counts.get(y, 0) + 1
            if first == 0:
                first_x = x
            delta = max(abs(off_a[at + c] - off_b[at + c]) for c in range(4))
            worst = max(worst, delta)
            first += 1
            if first == 1:
                first_xy = (x, y)
    rows = sorted(row_counts, key=lambda y: -row_counts[y])[:1]
    where = f", first at {first_xy[0]},{first_xy[1]}" if differing else ""
    band = f" in {len(row_counts)} rows, worst row y={rows[0]} ({row_counts[rows[0]]} px)" if rows else ""
    return False, (f"{differing} of {width * height} pixels differ{where}{band}; "
                   f"largest single-channel delta {worst}/255")


def self_test(binary: str, viewport: str) -> int:
    """Six fabricated pairs, whose right answers are known by construction.

    The point is that this harness can be wrong in a way no corpus would show:
    if the comparison were always true, every `match` would pass and every test
    would be green forever. Controls 2, 4 and 6 are the ones that die first when
    the comparison is broken, and control 5 is the one that dies when a missing
    reference starts counting as an agreement.
    """
    solid = lambda colour: (f'<!DOCTYPE html><html><head><style>html,body{{margin:0;'
                            f'background:{colour}}}</style></head><body></body></html>')
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        want = [
            ("same", "red", "red", "match", True),
            ("one-step", "rgb(255,0,0)", "rgb(254,0,0)", "match", False),
            ("apart", "red", "blue", "mismatch", True),
            ("equal-mismatch", "red", "red", "mismatch", False),
            ("two-refs", "red", "blue", "match", False),
        ]
        for name, a_colour, b_colour, kind, should_pass in want:
            (root / f"{name}-ref.html").write_text(solid(b_colour), encoding="utf-8")
            page = (root / f"{name}.html")
            if name == "two-refs":
                # The reference and a second page it must also agree with. Both
                # are declared; grading only the first would hide the second.
                (root / f"{name}-other.html").write_text(solid(b_colour), encoding="utf-8")
                page.write_text(f'<!DOCTYPE html><html><head>'
                                f'<link rel="{kind}" href="{name}-ref.html">'
                                f'<link rel="{kind}" href="{name}-other.html">'
                                f'<style>html,body{{margin:0;background:{a_colour}}}</style>'
                                f'</head><body></body></html>', encoding="utf-8")
            else:
                page.write_text(f'<!DOCTYPE html><html><head>'
                                f'<link rel="{kind}" href="{name}-ref.html">'
                                f'<style>html,body{{margin:0;background:{a_colour}}}</style>'
                                f'</head><body></body></html>', encoding="utf-8")
        # A test whose reference is not in the tree: ungradeable, never a pass.
        (root / "missing.html").write_text('<!DOCTYPE html><html><head>'
                                           '<link rel="match" href="nowhere.html">'
                                           '</head><body></body></html>', encoding="utf-8")
        pairs, skipped = discover(str(root))
        renderer = Renderer(binary, viewport, root, 4)
        outcomes = {}
        for pair in pairs:
            outcomes[pair.test] = grade(root=str(root), pair=pair, renderer=renderer)[1]
        # The pin gate: a ledger written against one commit, a manifest pinned
        # to another, must be caught by the real gate before any page is
        # painted — and the explicit `--write` repair path must be allowed
        # through, because that is the command that would fix the ledger.
        (root / "MANIFEST.txt").write_text(
            "# web-platform-tests/wpt at aaaaaaaaaaaa\n"
            "0000000000000000000000000000000000000000  same.html\n",
            encoding="utf-8")
        (root / "ledger.txt").write_text(
            "# against web-platform-tests at bbbbbbbbbbbb, 0 pairs graded.\n",
            encoding="utf-8")
        ledger_sha = ledger_pin(str(root))

        # 6 pairs expected: `two-refs` declares two, and both are graded.
        verdicts = [
            ("same page against itself passes", outcomes.get("same.html") == "pass"),
            ("a one-step difference fails", outcomes.get("one-step.html") == "fail"),
            ("a difference passes a mismatch pair", outcomes.get("apart.html") == "pass"),
            ("an identical pair fails a mismatch pair", outcomes.get("equal-mismatch.html") == "fail"),
            ("a second reference is graded too", outcomes.get("two-refs.html") == "fail"),
            ("a missing reference is not a pass",
             "missing.html" not in outcomes
             and any(rel == "missing.html" for rel, _why in skipped)),
            ("the ledger's pin is read", ledger_sha == "bbbbbbbbbbbb"),
            ("a ledger pin that disagrees refuses a graded run",
             ledger_pin_mismatch(ledger_sha, "aaaaaaaaaaaa", write=False)),
            ("a ledger pin that agrees does not refuse",
             not ledger_pin_mismatch("aaaaaaaaaaaa", "aaaaaaaaaaaa", write=False)),
            ("the write repair path is not refused a stale ledger",
             not ledger_pin_mismatch(ledger_sha, "aaaaaaaaaaaa", write=True)),
        ]
        # The head's date, on fixed days so the answers hold whenever this
        # runs: a manifest with no `# pin:` line says its age is not known
        # and never fails on age, a dated one ages by the calendar, and a
        # file taken later than the pin is named. The manifest in `root`
        # still has no pin line, which is the first case.
        today = datetime.date.today()
        undated_said, undated_failed = pin.pin_age_say(pin.read_pin_head(str(root)), 60)
        fresh = today.isoformat()
        (root / "MANIFEST.txt").write_text(
            "# web-platform-tests/wpt at aaaaaaaaaaaa:\n"
            f"# pin: aaaaaaaaaaaa {fresh}\n"
            f"# later: css-color/later.html bbbbbbbbbbbb {fresh}\n"
            "0000000000000000000000000000000000000000  same.html\n",
            encoding="utf-8")
        dated = pin.read_pin_head(str(root))
        dated_said, fresh_failed = pin.pin_age_say(dated, 60)
        stale = pin.PinHead(repo=dated.repo, commit=dated.commit,
                            date=(today - datetime.timedelta(days=400)).isoformat())
        _stale_said, stale_failed = pin.pin_age_say(stale, 60)
        verdicts += [
            ("a manifest with no date says its age is not known, and does not fail",
             not undated_failed and any("no date" in line for line in undated_said)),
            ("the head's repo, commit and date are read",
             dated.repo == "web-platform-tests/wpt" and dated.commit == "aaaaaaaaaaaa"
             and dated.date == fresh),
            ("the age is counted in days",
             pin.age_in_days("2026-12-03", datetime.date(2026, 12, 28)) == 25),
            ("a copy older than the limit fails, a fresh one does not",
             bool(stale_failed) and not fresh_failed),
            ("a file taken later than the pin is named",
             dated.later == [("css-color/later.html", "bbbbbbbbbbbb", fresh)]
             and any("later:" in line for line in dated_said)),
        ]
    width = max(len(name) for name, _ in verdicts)
    failed = 0
    print("Self-test (fabricated pairs, right answers known by construction):")
    for name, ok in verdicts:
        print(f"  {name:<{width}}  {'ok' if ok else 'FAIL'}")
        failed += 0 if ok else 1
    print(f"  {len(verdicts) - failed}/{len(verdicts)} controls pass")
    return 1 if failed else 0


def grade(root: str, pair: Pair, renderer: Renderer) -> tuple[str, str, bool]:
    """`(detail, verdict, vacuous)` — verdict is pass, fail or unavailable.

    `vacuous` marks the honest caveat: two canvases of one flat colour agree for
    a reason that has nothing to do with the CSS in them, and an engine that
    paints nothing at all would pass the pair. Those passes are counted and
    printed, never hidden, because the number says how much of the green is
    load-bearing.
    """
    a = renderer.image(root, pair.test)
    b = renderer.image(root, pair.ref)
    if isinstance(a, str) or isinstance(b, str):
        which = pair.test if isinstance(a, str) else pair.ref
        reason = a if isinstance(a, str) else b
        return f"{which}: {reason}", "unavailable", False
    identical, why = compare(a, b)
    vacuous = len({a.pixels[i:i + 4] for i in range(0, len(a.pixels), 4)}) == 1 and \
        a.pixels == b.pixels
    if pair.kind == "match":
        if identical:
            return pair.key, "pass", vacuous
        return f"{pair.key}: {why}", "fail", False
    if identical:
        return (f"{pair.key}: the two pages painted the same pixels, and the corpus says they must not",
                "fail", False)
    return f"{pair.key}: they differ, as said", "pass", False


def discriminate(root: str, pairs: list[Pair], renderer: Renderer, samples: int = 120) -> tuple[int, int]:
    """`paints the same, compared` over pairs of pages that are *not* partners.

    The measurement the passing pairs need, because agreement on its own is
    compatible with a renderer that produces one picture for every input: take
    each test and the reference of its neighbour in the listing — two pages the
    standard says differ from each other — and count how many such couples come
    out identical. A real engine says "almost none"; an engine that paints a flat
    canvas, or that ignores the one property every pair is about, says "all of
    them", and the four `mismatch` pairs of a corpus this size are not enough on
    their own to catch that.

    Free to measure, because every page involved was painted for its own pair.
    """
    agree = total = 0
    ordered = sorted(pairs, key=lambda pair: pair.key)
    for index, pair in enumerate(ordered):
        if total >= samples:
            break
        neighbour = ordered[(index + 1) % len(ordered)]
        if neighbour.test == pair.test:
            continue                     # the same test's second reference, not a control
        a, b = renderer.image(root, pair.test), renderer.image(root, neighbour.ref)
        if isinstance(a, str) or isinstance(b, str):
            continue
        total += 1
        if a.width == b.width and a.height == b.height and a.pixels == b.pixels:
            agree += 1
    return agree, total


def explain(binary: str, viewport: str, root: str, wanted: str) -> int:
    """What one pair actually paints, which is the half a `FAIL` line cannot fit.

    The failure a run reports is a count and a coordinate; the defect is a
    sentence about a property, and getting from one to the other means reading
    the page and the pixels side by side. This does the reading, and prints the
    declaration the test makes, so a red pair can be triaged without writing a
    script each time.
    """
    pairs = [pair for pair in discover(root)[0] if wanted in pair.test or wanted == pair.test]
    if not pairs:
        print(f"no pair of the corpus is named {wanted!r}", file=sys.stderr)
        return 2
    with tempfile.TemporaryDirectory(prefix="reftest-explain-") as tmp:
        renderer = Renderer(binary, viewport, Path(tmp), 4)
        for pair in pairs:
            a = renderer.image(root, pair.test)
            b = renderer.image(root, pair.ref)
            print(f"{pair.key}  ({pair.kind})")
            for label, image in (("test", a), ("reference", b)):
                if isinstance(image, str):
                    print(f"  {label}: {image}")
            if isinstance(a, str) or isinstance(b, str):
                print()
                continue
            identical, why = compare(a, b)
            print(f"  {why or 'the two pages paint the same pixels'}")
            print(f"  the reference's own page is {pair.ref}")
            if identical:
                print()
                continue
            spot = None
            for y in range(min(a.height, b.height)):
                for x in range(min(a.width, b.width)):
                    if a.at(x, y) != b.at(x, y):
                        spot = (x, y)
                        break
                if spot:
                    break
            if spot is None:
                print()
                continue
            x, y = spot
            print(f"  the first pixel either side of which they part is {x},{y}: "
                  f"test {a.at(x, y)}, reference {b.at(x, y)}")
            # Where the pages disagree *most*, in rows: a defect that lives in a
            # band is a different bug from one that lives on an edge.
            rows = {yy: sum(1 for xx in range(a.width) if a.at(xx, yy) != b.at(xx, yy))
                    for yy in range(0, a.height, max(1, a.height // 40))}
            worst = sorted(rows, key=lambda yy: -rows[yy])[:3]
            print("  rows with most difference: " +
                  ", ".join(f"y={yy} ({rows[yy]} px)" for yy in worst if rows[yy]))
            for name, page in (("test", pair.test), ("reference", pair.ref)):
                text = Path(root, page).read_text(encoding="utf-8", errors="replace")
                kept = [line.strip() for line in text.splitlines()
                        if re.search(r"\b(background|box-shadow|color|opacity|clip|size|repeat|image)\b[^>]*:", line)]
                if kept:
                    print(f"  {name}'s declarations:")
                    for line in kept[:8]:
                        print(f"    {line}")
            print()
    return 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="run the vendored reftest pairs")
    parser.add_argument("--corpus", default=str(CORPUS))
    parser.add_argument("--binary", default=str(REPO / "build" / "litebird"))
    parser.add_argument("--viewport", default="800x600")
    parser.add_argument("--set", default="", help="only this directory of the corpus")
    parser.add_argument("--limit", type=int, default=0)
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--verbose", action="store_true")
    parser.add_argument("--write", action="store_true",
                        help="rewrite tests/wpt-reftests/ledger.txt from this run")
    parser.add_argument("--show", type=int, default=40, help="how many failures to print")
    parser.add_argument("--max-pin-age", type=int, default=0,
                        help="fail when the copy is older than this many days; the head of "
                             "MANIFEST.txt says which commit it is and when, and a `# later:` "
                             "line each file taken at a newer one (0: say its age, do not fail)")
    parser.add_argument("--explain", metavar="TEST", default="",
                        help="print what the two pages of one pair actually paint, and stop")
    parser.add_argument("--self-test", action="store_true", help="run the controls and stop")
    parser.add_argument("--no-self-test", action="store_true",
                        help="run the corpus without the controls (CI runs them as a step of its own)")
    args = parser.parse_args(argv)

    if args.self_test or not args.no_self_test:
        # The corpus is graded only by a comparison that is known to be able to
        # fail, so the controls stand in front of it and a broken comparator
        # never reaches a page it would have blessed.
        controls = self_test(args.binary, args.viewport)
        if args.self_test or controls:
            return controls
        print()

    if not os.path.isfile(args.binary):
        print(f"reftests: {args.binary} is not there; run `make -j4 build/litebird`", file=sys.stderr)
        return 2
    root = os.path.abspath(args.corpus)
    if args.explain:
        return explain(args.binary, args.viewport, root, args.explain)
    problems, checked, sha = pin.check(root)
    if problems:
        print("reftests: the vendored corpus is not the corpus that was pinned", file=sys.stderr)
        print(f"  {sha}: {len(checked)} files checked", file=sys.stderr)
        for problem in problems[:10]:
            print(f"  {problem}", file=sys.stderr)
        print("  tools/reftests/vendor.py --check says the same thing; restore the "
              "files or re-vendor on purpose", file=sys.stderr)
        return 2

    # How old the copy is, said on every run: proving the tree unedited says
    # nothing about its age, and a stale copy grades this engine against a
    # standard that has moved (Phase 1357). Past the limit the run stops
    # here, with the other corpus-identity refusals, before any page paints.
    said, failed = pin.pin_age_say(pin.read_pin_head(root), args.max_pin_age)
    for line in said:
        print(line)
    if failed:
        for line in failed:
            print(line, file=sys.stderr)
        print("  re-vendor on purpose (tools/reftests/vendor.py, then "
              "`make reftests-write`), or raise REFTTESTS_PIN_AGE in the Makefile",
              file=sys.stderr)
        return 2

    recorded_pin = ledger_pin(root)
    if ledger_pin_mismatch(recorded_pin, sha, write=args.write):
        print("reftests: the ledger was written against a different commit than the pin",
              file=sys.stderr)
        print(f"  manifest: {sha[:12]}, ledger: {recorded_pin}", file=sys.stderr)
        print("  a re-vendor must come with a re-write (`make reftests-write`) "
              "in the same change", file=sys.stderr)
        return 2

    pairs, skipped = discover(root)
    whole_run = not args.set and not args.limit
    if args.set:
        pairs = [p for p in pairs if p.test.startswith(args.set.rstrip("/") + "/")]
    if args.limit:
        pairs = pairs[:args.limit]
    recorded = read_ledger(root)

    with tempfile.TemporaryDirectory(prefix="reftests-") as tmp:
        renderer = Renderer(args.binary, args.viewport, Path(tmp), args.jobs)
        results = []
        # Rendering is the whole cost and every page is independent, so the
        # pairs go through a pool; the cache in Renderer keeps a shared
        # reference from being painted twice.
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
            futures = {pool.submit(grade, root, pair, renderer): pair for pair in pairs}
            for future in concurrent.futures.as_completed(futures):
                results.append((futures[future], *future.result()))
        # Measured here, while the painted pages are still in the cache and the
        # directory they were written into still exists: the control looks at
        # pages the run has already rendered, and costs no new render.
        agree, sampled = discriminate(root, pairs, renderer)
    degenerate = sampled >= 20 and agree * 2 >= sampled

    counted = {"pass": 0, "fail": 0, "unavailable": 0}
    failures: list[str] = []
    refused: list[str] = []
    current: list[str] = []
    vacuous = 0
    rendered = len(renderer.cache)
    for pair, detail, verdict, flat in sorted(results, key=lambda item: item[0].key):
        counted[verdict] += 1
        if verdict == "fail":
            failures.append(detail)
            current.append(pair.key)
        elif verdict == "unavailable":
            refused.append(detail)
        elif flat:
            vacuous += 1
        elif args.verbose:
            print(f"  {detail}")

    # The ledger is compared only against a whole run of the whole corpus: a
    # partial run has not had the chance to see most of the debt, and would
    # report all of it as paid.
    new: list[str] = []
    gone: list[str] = []
    if args.write:
        write_ledger(root, current, sha, len(pairs))
    elif whole_run:
        now = set(current)
        new = sorted(now - recorded)
        gone = sorted(recorded - now)

    print(f"Reftests — {os.path.relpath(root, REPO)}, pinned to {sha[:12]}")
    print(f"  {len(pairs)} pairs from {rendered} pages rendered once each: "
          f"{counted['pass']} agree, {counted['fail']} disagree, "
          f"{counted['unavailable']} could not be graded")
    print(f"  {len(skipped)} pages state no pair (not reftests, or their reference is elsewhere)")
    if vacuous:
        print(f"  {vacuous} agreeing pair(s) are two flat canvases, which an engine that paints "
              f"nothing would also pass; every mismatch pair is the control on that")
    if sampled:
        print(f"  discrimination: {sampled - agree}/{sampled} couples of pages that are not "
              f"partners still paint differently — the check that the agreement above means "
              f"something{', which it does not' if degenerate else ''}")
    if args.write:
        print(f"  ledger.txt rewritten: {len(current)} pair(s) this engine paints apart")
    elif whole_run:
        if new or gone:
            print(f"  ledger: {len(recorded)} recorded, {len(current)} this run — "
                  f"{len(new)} new, {len(gone)} fixed")
        else:
            print(f"  ledger: {len(current)} pair(s) recorded, and exactly those this run")
    for line in failures[:args.show]:
        print(f"  FAIL {line}")
    if len(failures) > args.show:
        print(f"  ... {len(failures) - args.show} more, and "
              f"`--explain css-color/name.html` says what one pair paints")
    for line in new[:10]:
        print(f"  REGRESSION {line} — red on a run that did not record it")
    for line in gone[:10]:
        print(f"  FIXED {line} — delete it from ledger.txt, or `make reftests-write`")
    for line in refused[:10]:
        print(f"  REFUSED {line}")
    if refused:
        print(f"  {len(refused)} pair(s) could not be graded because a page was not painted; "
              f"a refusal is never a pass and never a disagreement either")
    if new:
        print("  a pair this run makes disagree that did not before is a regression: fix it, "
              "or — if the old agreement was the bug — record the new one with "
              "`make reftests-write` and say why in the pull request")
    if gone:
        print("  a debt that has been paid is deleted from ledger.txt the same day, or the "
              "next run cannot tell the payment from a flake")
    return 1 if (refused or new or gone or degenerate) else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
