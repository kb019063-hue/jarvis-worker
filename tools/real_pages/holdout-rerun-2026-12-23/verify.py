#!/usr/bin/env python3
"""Strictly verify the December 23 holdout evidence, without grading visual parity as a gate."""

import argparse
import json
import math
from pathlib import Path
import re
import sys


HERE = Path(__file__).resolve().parent
FROZEN = HERE.parent
HOLDOUTS = ("01", "02")
BROWSER = "HeadlessChrome/131.0.6778.0"
SIZE = (800, 600)
# An independent expectation for this checkpoint, not an engine gate. The
# frozen steps are still the source of truth for the individual assertions.
NATIVE_FAILURES = {
    ("01", "H4"): ["no clickable target: .todo-list .toggle", "incomplete trace"],
    ("02", "H1"): ["initially hidden: 'false', wanted 'true'", "hidden again: 'false', wanted 'true'"],
    ("02", "H2"): ["result after change events: 'Result: 0', wanted 'Result: 42'"],
}
# The committed JSON is checked against these independently recorded counts as
# well as (when --runs is supplied) the PNGs themselves.
PIXELS = {
    "01": {
        "H1": {"before": 18815, "after": 110980},
        "H2": {"before": 91472, "after": 101424},
        "H3": {"before": 638, "open": 6199, "after": 638},
        "H4": {"before": 112236, "added": 153910, "after": 153438},
    },
    "02": {
        "H1": {"before": 2266, "after": 3620},
        "H2": {"before": 25460, "after": 29431},
        "H3": {"before": 7684, "after": 11349},
        "H4": {"before": 39427, "after": 59202},
    },
}


class EvidenceError(ValueError):
    """A file does not describe the frozen gates or this dated checkpoint."""


def need(condition, message):
    if not condition:
        raise EvidenceError(message)


def same(got, want):
    if type(got) is not type(want):
        return False
    if isinstance(want, dict):
        return got.keys() == want.keys() and all(same(got[key], want[key]) for key in want)
    if isinstance(want, (list, tuple)):
        return len(got) == len(want) and all(same(a, b) for a, b in zip(got, want))
    return got == want


def equal(got, want, where):
    need(same(got, want), f"{where}: got {got!r}, wanted {want!r}")


def load(path):
    try:
        return json.loads(path.read_text())
    except (OSError, ValueError) as error:
        raise EvidenceError(f"{path}: {error}") from error


def frozen(holdout):
    root = FROZEN / f"holdout-{holdout}"
    manifest = load(root / "manifest.json")
    steps = load(root / "steps.json")
    ids = [page["id"] for page in manifest["pages"]]
    equal(ids, ["H1", "H2", "H3", "H4"], f"holdout-{holdout} manifest IDs")
    equal(list(steps), ids, f"holdout-{holdout} steps IDs")
    equal(manifest["viewport"], list(SIZE), f"holdout-{holdout} viewport")
    return ids, steps


def rows_by_id(rows, ids, where):
    need(isinstance(rows, list), f"{where}: expected rows as a list")
    need(all(isinstance(row, dict) for row in rows), f"{where}: non-object row")
    equal([row.get("id") for row in rows], ids, f"{where}: row IDs/order")
    return {row["id"]: row for row in rows}


def actions(steps):
    return [(op, arg) for op, arg, *rest in steps if op in ("read", "click")]


def coordinates(x, y, where):
    need(isinstance(x, (int, float)) and not isinstance(x, bool) and math.isfinite(x), f"{where}: invalid x {x!r}")
    need(isinstance(y, (int, float)) and not isinstance(y, bool) and math.isfinite(y), f"{where}: invalid y {y!r}")
    need(0 <= x < SIZE[0] and 0 <= y < SIZE[1], f"{where}: coordinates {x!r},{y!r} outside viewport")


def hit(selector, value, where):
    need(isinstance(value, str), f"{where}: hit must be text")
    match = re.fullmatch(re.escape(selector) + r" @ ([^,]+),([^ ]+) -> (.+)", value)
    need(match is not None, f"{where}: malformed hit or wrong selector: {value!r}")
    try:
        coordinates(float(match[1]), float(match[2]), where)
    except ValueError as error:
        raise EvidenceError(f"{where}: invalid hit coordinates {value!r}") from error
    return match[3]


def reference(data, ids, steps, where):
    need(isinstance(data, dict), f"{where}: expected reference object")
    equal(data.get("browser"), BROWSER, f"{where}: browser")
    rows = rows_by_id(data.get("rows"), ids, where)
    for tid, row in rows.items():
        label = f"{where}/{tid}"
        need(row.get("pass") is True, f"{label}: reference gate did not pass")
        equal(row.get("missing"), [], f"{label}: missing assets")
        equal(row.get("errors"), [], f"{label}: page errors")
        expected = []
        wants = {op[1]: op[3] for op in steps[tid] if op[0] == "read"}
        for op, arg in actions(steps[tid]):
            if op == "read":
                expected.append({"check": arg, "want": wants[arg], "got": wants[arg]})
            else:
                expected.append({"click": arg})
        trace = row.get("trace")
        need(isinstance(trace, list) and len(trace) == len(expected), f"{label}: missing or extra reference trace entries")
        for i, (entry, action) in enumerate(zip(trace, expected)):
            position = f"{label} trace {i + 1}"
            need(isinstance(entry, dict), f"{position}: non-object entry")
            if "check" in action:
                equal(entry, action, position)
            else:
                equal(set(entry), {"click", "x", "y"}, position)
                equal(entry.get("click"), action["click"], position)
                coordinates(entry.get("x"), entry.get("y"), position)
    return len(rows)


def native(data, ids, steps, holdout, where):
    rows = rows_by_id(data, ids, where)
    for tid, row in rows.items():
        label = f"{where}/{tid}"
        need(row.get("exit") == 0 and type(row.get("exit")) is int, f"{label}: native process did not exit 0")
        seconds = row.get("seconds")
        need(isinstance(seconds, (int, float)) and not isinstance(seconds, bool) and math.isfinite(seconds) and seconds >= 0,
             f"{label}: invalid timing {seconds!r}")
        expected_failures = NATIVE_FAILURES.get((holdout, tid), [])
        need(row.get("pass") is (not expected_failures), f"{label}: wrong checkpoint pass flag")
        equal(row.get("failures"), expected_failures, f"{label}: failures")
        wants = {op[1]: op[3] for op in steps[tid] if op[0] == "read"}
        expected_actions = actions(steps[tid])
        if (holdout, tid) == ("01", "H4"):
            expected_actions = expected_actions[:-2]  # frozen driver stopped after the wrong hit
        trace = row.get("trace")
        need(isinstance(trace, list) and len(trace) == len(expected_actions), f"{label}: missing or extra native trace entries")
        for i, (entry, (op, arg)) in enumerate(zip(trace, expected_actions)):
            position = f"{label} trace {i + 1}"
            need(isinstance(entry, dict), f"{position}: non-object entry")
            if op == "read":
                equal(set(entry), {"check", "want", "got"}, position)
                equal(entry.get("check"), arg, position)
                equal(entry.get("want"), wants[arg], position)
                need(isinstance(entry.get("got"), str), f"{position}: got must be a string")
                if (holdout, tid, arg) in {("02", "H1", "initially hidden"), ("02", "H1", "hidden again")}:
                    equal(entry.get("got"), "false", position)
                elif (holdout, tid, arg) == ("02", "H2", "result after change events"):
                    equal(entry.get("got"), "Result: 0", position)
                else:
                    equal(entry.get("got"), wants[arg], position)
            else:
                equal(set(entry), {"hit"}, position)
                target = hit(arg, entry.get("hit"), position)
                if (holdout, tid, arg) == ("01", "H4", ".todo-list .toggle"):
                    equal(target, "label#", position)
    return sum(row["pass"] for row in rows.values())


def trace_log(path, steps, where):
    try:
        text = path.read_text()
    except OSError as error:
        raise EvidenceError(f"{path}: {error}") from error
    reads = iter(op[1] for op in steps if op[0] == "read")
    trace = []
    blocked = []
    ended = 0
    for line in text.splitlines():
        if line.startswith("READ\t"):
            got = line[5:]
            # The committed evidence writes <empty> for a raw empty READ to
            # avoid trailing whitespace; a fresh frozen run writes just READ\t.
            if got == "<empty>":
                got = ""
            key = next(reads, None)
            need(key is not None, f"{where}: unexpected READ in native log")
            trace.append({"check": key, "got": got})
        elif line.startswith("HIT\t"):
            trace.append({"hit": line[4:]})
        elif line.startswith("BLOCKED\t"):
            blocked.append(line[8:])
        elif line == "END":
            ended += 1
    equal(ended, 1, f"{where}: native END marker")
    return trace, blocked


def logs(directory, data, steps, holdout):
    for row in data:
        tid = row["id"]
        path = directory / f"{tid}.log"
        trace, blocked = trace_log(path, steps[tid], f"holdout-{holdout}/{tid}.log")
        expected = []
        for entry in row["trace"]:
            if "check" in entry:
                expected.append({"check": entry["check"], "got": entry["got"]})
            else:
                expected.append({"hit": entry["hit"]})
        equal(trace, expected, f"{path}: trace differs from litebird.json")
        expected_blocked = ["no clickable target: .todo-list .toggle"] if (holdout, tid) == ("01", "H4") else []
        equal(blocked, expected_blocked, f"{path}: BLOCKED lines")


def worker_diagnostic(directory):
    path = directory / "worker-diagnostic.log"
    try:
        lines = path.read_text().splitlines()
    except OSError as error:
        raise EvidenceError(f"{path}: {error}") from error
    reads = []
    hits = []
    events = []
    for line in lines:
        if line.startswith("READ\t"):
            got = line[5:]
            value = "" if got == "<empty>" else got
            reads.append(value)
            events.append(("read", value))
        elif line.startswith("HIT\t"):
            hits.append(line[4:])
            events.append(("hit", line[4:].split(" @ ", 1)[0]))
        elif line.startswith("BLOCKED\t"):
            raise EvidenceError(f"{path}: diagnostic was blocked: {line}")
    equal(reads, ["function", "number1", "number2", "06", "number2", "", "07", "Result: 0"], f"{path}: observations")
    equal(events, [("read", "function"), ("hit", "#number1"), ("read", "number1"), ("read", "number2"),
                   ("read", "06"), ("hit", "#number2"), ("read", "number2"), ("read", ""),
                   ("read", "07"), ("read", "Result: 0")], f"{path}: event order")
    equal(len(hits), 2, f"{path}: hit count")
    equal(hit("#number1", hits[0], str(path)), "input#number1", f"{path}: first target")
    equal(hit("#number2", hits[1], str(path)), "input#number2", f"{path}: second target")
    equal(lines.count("END"), 1, f"{path}: END marker")


def frames(directory, holdout, ids, steps, pixels):
    data = rows_by_id(load(directory / "review.json"), ids, f"holdout-{holdout} review")
    for tid, row in data.items():
        stages = ["before", *(op[1] for op in steps[tid] if op[0] == "shot"), "after"]
        equal(list(PIXELS[holdout][tid]), stages, f"holdout-{holdout}/{tid}: checkpoint frame stages")
        equal(set(row), {"id", "frames"}, f"holdout-{holdout}/{tid}: review fields")
        entries = row["frames"]
        need(isinstance(entries, dict), f"holdout-{holdout}/{tid}: frames must be an object")
        equal(list(entries), stages, f"holdout-{holdout}/{tid}: frame stages")
        for stage in stages:
            entry = entries[stage]
            expected = {"different_pixels": PIXELS[holdout][tid][stage], "pixels": SIZE[0] * SIZE[1], "exact": False}
            equal(entry, expected, f"holdout-{holdout}/{tid}/{stage}: pixel review")
            if pixels:
                from pixel_diff import compare
                reference = directory / f"{tid}-ref-{stage}.png"
                native = directory / f"{tid}-lite-{stage}.png"
                if not reference.is_file() or not native.is_file():
                    raise EvidenceError(f"holdout-{holdout}/{tid}/{stage}: missing {reference} or {native}")
                try:
                    actual = compare(reference, native)
                except (OSError, ValueError) as error:
                    raise EvidenceError(f"holdout-{holdout}/{tid}/{stage}: {error}") from error
                equal(actual, entry, f"holdout-{holdout}/{tid}/{stage}: PNGs differ from review.json")


def verify(holdout, directory, pixels=False):
    ids, steps = frozen(holdout)
    reference_data = load(directory / "reference.json")
    native_data = load(directory / "litebird.json")
    ref_count = reference(reference_data, ids, steps, f"holdout-{holdout} reference")
    native_count = native(native_data, ids, steps, holdout, f"holdout-{holdout} native")
    logs(directory, native_data, steps, holdout)
    frames(directory, holdout, ids, steps, pixels)
    if holdout == "02":
        worker_diagnostic(directory)
    return ref_count, native_count


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runs", type=Path, metavar="ROOT", help="verify ROOT/results-01 and ROOT/results-02, including PNGs (needs Pillow), not just committed evidence")
    args = parser.parse_args(argv)
    try:
        for holdout in HOLDOUTS:
            directory = args.runs / f"results-{holdout}" if args.runs else HERE / f"holdout-{holdout}"
            ref_count, native_count = verify(holdout, directory, pixels=args.runs is not None)
            failures = ", ".join(tid for n, tid in NATIVE_FAILURES if n == holdout)
            frame_count = sum(len(stages) for stages in PIXELS[holdout].values())
            print(f"holdout-{holdout}: Chromium {ref_count}/4, Litebird {native_count}/4; failures: {failures}; {frame_count} frame pairs checked{' against PNGs' if args.runs else ''}")
        return 0
    except (EvidenceError, ModuleNotFoundError) as error:
        print(error, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
