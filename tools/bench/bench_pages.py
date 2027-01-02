#!/usr/bin/env python3
"""A whole page, from bytes to painted PNG, beside Chromium on the same page.

Run: python3 tools/bench/bench_pages.py build/litebird
     python3 tools/bench/bench_pages.py build/litebird --runs 5 --json build/bench-pages/pages.json
     python3 tools/bench/bench_pages.py build/litebird --no-reference

Every other target in `tools/bench/` measures one stage: `bench-js-core` the
evaluator, `bench-floats` float placement, `bench-styles` inline styles,
`bench-css` the whitespace of a tokenizer. None of them measures what a reader
of ROADMAP.md's "real pages" wave feels: one document opened, styled, laid
out, painted and written out as an image.

The pages are the real ones `tools/real_pages/` already freezes -- the
publishers' own HTML and assets at the revisions in
`tools/real_pages/pages.json`, fetched by `capture.py` from codeload.github.com
-- not hand-written stand-ins. They are served to both engines from one local
tree: the engine through `--map-origin`, Chromium through a loopback HTTP
server. Nothing is fetched from the network at run time, so both engines read
the same bytes.

What is timed, per run, for both engines: a fresh process, the page, its
stylesheets and scripts, the load event, and a screenshot of the 800x600
viewport. Launch is inside the window because opening a page is what is being
compared; the browser package's one-time extraction of its binary is not.
Chromium is also timed warm -- one browser, a fresh page per run -- because its
cold number is mostly its own start-up, and a reader should see both.

The number to read is the ratio, not the milliseconds: milliseconds move with
the machine. A ratio below 1.0 means the engine painted the page sooner than
Chromium did, cold. It does **not** say the page looks the same: this target
times painting, it does not grade pixels, and `tools/real_pages/` records that
the engine's frames are not pixel-identical to the reference's.

A page that animates is painted at the first frame it reaches: the engine gives
a page one animation frame, counted, so the page stops at the same place on a
slow machine and a fast one. Work that is always due at once is stopped only
when it has both run 20,000 turns and taken 250 ms -- a page that waits 30 ms by
asking the clock runs the turns but not the time, a page waiting on a slow fetch
runs the time but not the turns, and only a page that never yields does both.
It says which limit ended it on stderr, and is named under the table. Its number is that frame against Chromium's screenshot after the load
event, which is a few frames later in the same intro -- a comparison of opening
a page, not of the same paint. A page the engine's 10 s *wall* limit stops is
different: it was never opened, and gets no ratio.

`--frames N` asks the question the first frame cannot: what one more frame
costs once the page is running. The engine is asked for N frames past the
first (`--frames=N --stages`, so the first paint's stages are split too) and
Chromium for the same N through `page_time.cjs --frames N`, which times the
page's own work inside its requestAnimationFrame callbacks. The engine's
number is the frame's callbacks plus its style, layout, display list and
raster; Chromium's is the page's own callback work. They are not the same
quantity -- the engine re-lays the page out per frame, Chromium's compositor
does not count here -- and neither is a claim that the frames look alike.
`fps` is derived from a median, not paced by any clock. A static page
schedules no frame; nothing is invented for it.

`--max-ratio N` turns the report into a check: the run fails when a page is
slower than N times Chromium cold, and it fails **closed**. A page whose
Chromium samples did not all run, a page the engine's wall limit stopped, and a
page with no reference at all are failures too: a gate that passes on one
sample out of three, or on no data, is not a gate. Without `--max-ratio`
nothing is gated (which is what `make bench-pages` does unless
`BENCH_PAGES_MAX_RATIO` is set); an incomplete comparison then exits 0 but is
printed with a `*` and counted in the JSON, because a report may be partial and
must not pretend it is not.
"""

from __future__ import annotations

import argparse
import functools
import http.server
import json
import os
import shutil
import statistics
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SITES_JSON = ROOT / "tools" / "real_pages" / "pages.json"
ORIGIN = "http://bench.test"

# Seven pages, five publishers, five shapes: two PEP articles (including the
# largest, 120 KB of HTML and a stylesheet), a Git manual page, a text tool,
# the 2048 game (its own scripts and stylesheet), Hextris (canvas and
# animation), and the Punycode editor. `path` is exactly what pages.json has;
# a directory means its index.html.
DEFAULT_PAGES = [
    ("pep-0008", "pep", "pep-0008/"),
    ("pep-0257", "pep", "pep-0257/"),
    ("git-add", "git", "git-add.html"),
    ("byte-counter", "tool", "byte-counter/"),
    ("2048", "2048", "index.html"),
    ("hextris", "hex", "index.html"),
    ("punycode", "tool", "punycode/"),
]


def page_file(sites: Path, source: str, path: str) -> Path:
    base = sites / source / path
    return base / "index.html" if path.endswith("/") else base


def page_url(port: int, source: str, path: str) -> str:
    return f"http://127.0.0.1:{port}/{source}/{path}"


def page_args(sites: Path, source: str, path: str) -> list[str]:
    return [f"--map-origin={ORIGIN}={sites}", f"--url={ORIGIN}/{source}/{path}"]


def median(values: list[float]) -> float:
    return statistics.median(values)


def timed(argv: list[str], cwd: Path, timeout: float) -> tuple[float, int, str, str]:
    started = time.perf_counter()
    done = subprocess.run(argv, cwd=cwd, capture_output=True, text=True, timeout=timeout)
    return time.perf_counter() - started, done.returncode, done.stderr, done.stdout


def captures(sites: Path) -> str:
    """Fetch the frozen pages when they are not there, as `make xml-conformance` does."""
    if (sites / "pep" / ".revision").is_file():
        return ""
    if not shutil.which("python3"):
        return f"{sites} holds no capture and python3 is not here to fetch one"
    fetched = subprocess.run([sys.executable, str(ROOT / "tools" / "real_pages" / "capture.py"), str(sites)],
                             capture_output=True, text=True)
    if fetched.returncode != 0:
        return (f"the frozen pages could not be captured into {sites}: "
                f"{(fetched.stderr or fetched.stdout).strip()[:300]}")
    return ""


def reference_version(directory: Path) -> str:
    """The reference browser's version, installed on first use (Chromium 158)."""
    sys.path.insert(0, str(ROOT / "tools" / "reference"))
    try:
        import diff_reference  # noqa: E402  (the path has to be set first)
    except Exception as error:  # pragma: no cover - a broken checkout, not a page
        print(f"note: tools/reference/diff_reference.py could not be imported: {error}",
              file=sys.stderr)
        return ""
    found = diff_reference.reference_root(str(directory))
    return found


class QuietHandler(http.server.SimpleHTTPRequestHandler):
    """The loopback server each engine reads the same bytes from, without a log line a page."""

    def log_message(self, *args, **kwargs):  # noqa: ARG002 - the signature is the base's
        pass


def serve(directory: Path) -> tuple[http.server.ThreadingHTTPServer, int]:
    handler = functools.partial(QuietHandler, directory=str(directory))
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    return server, server.server_address[1]


def chromium_run(node: str, reference: Path, url: str, runs: int, out_dir: Path,
                 name: str, warm: bool, timeout: float, frames: int = 0) -> dict | None:
    out = out_dir / f"{name}{'.warm' if warm else ''}.chromium.json"
    shot = out_dir / f"{name}{'.warm' if warm else ''}.chromium.png"
    argv = [node, str(ROOT / "tools" / "bench" / "page_time.cjs"), "--url", url,
            "--runs", str(runs), "--out", str(out), "--shot", str(shot)]
    if frames > 0:
        argv += ["--frames", str(frames)]
    if warm:
        argv.append("--warm")
    env = dict(os.environ)
    env["NODE_PATH"] = str(reference / "node_modules")
    lib = reference / "lib" / "lib"
    if lib.is_dir():
        env["LD_LIBRARY_PATH"] = f"{lib}{':' + env['LD_LIBRARY_PATH'] if env.get('LD_LIBRARY_PATH') else ''}"
    done = subprocess.run(argv, cwd=ROOT, capture_output=True, text=True, timeout=timeout, env=env)
    if done.returncode != 0:
        print(f"  chromium failed on {name}: {(done.stderr or done.stdout).strip()[:300]}",
              file=sys.stderr)
        return None
    try:
        return json.loads(out.read_text())
    except (OSError, json.JSONDecodeError) as error:
        print(f"  chromium wrote no answer for {name}: {error}", file=sys.stderr)
        return None


# The engine says two different things when it stops a one-shot host with
# callbacks still due, and they mean different things to this tool. A wall
# stop is a page that never got opened: the limit, not the page, and no ratio.
# A cut-off is a page that animates: it was painted at the first frame it
# reached, which is the work Chromium's screenshot is asked for, so its number
# is reported -- and named in a line of its own, because it is a first frame
# and not a load the page had finished.
WALL_STOP = "the event loop was stopped after"
# The two lines a settle that ran out of the work it was given says: one
# animation frame's worth (a page that animates) and the turns-and-time pair
# that stops work which is always due at once (a page that never yields).
CUT_OFF = ("the page was painted after", "the page's callbacks were cut off")


def engine_end(stderr: str) -> str:
    """Which of the engine's limits ended a run: `wall`, `cut-off` or neither."""
    if WALL_STOP in stderr:
        return "wall"
    if any(line in stderr for line in CUT_OFF):
        return "cut-off"
    return ""


# The steady-state line the engine prints for --frames=N, and the stages line
# for --stages. Both are one line of key=number fields on stdout, so a run's
# answer can be read back without a second flag or a JSON file.
STEADY_PREFIX = "steady:"
STAGES_PREFIX = "stages:"


def _keyed_line(stdout: str, prefix: str) -> dict | None:
    for line in stdout.splitlines():
        stripped = line.strip()
        if stripped.startswith(prefix):
            fields = {}
            for item in stripped[len(prefix):].split():
                key, sep, value = item.partition("=")
                if not sep:
                    return None  # a malformed line is a bug in the engine, not a number to guess
                try:
                    fields[key] = float(value) if "." in value or "e" in value else int(value)
                except ValueError:
                    fields[key] = value
            return fields
    return None


def parse_steady(stdout: str) -> dict | None:
    """The engine's `steady:` line: what N frames past the first cost."""
    return _keyed_line(stdout, STEADY_PREFIX)


def parse_stages(stdout: str) -> dict | None:
    """The engine's `stages:` line: what the first paint spent, stage by stage."""
    return _keyed_line(stdout, STAGES_PREFIX)


def frame_fps(median_ms: float | None) -> float | None:
    """Frames a second, derived from a median per-frame cost. It is a
    derivation, not a measurement: no clock is paced here."""
    return None if not median_ms else round(1000.0 / median_ms, 1)


def gate_problems(rows: list[dict], max_ratio: float) -> list[str]:
    """What a gated run refuses. Every page must have a full comparison and be inside the limit.

    Fail closed: a page the wall limit stopped, a page whose Chromium samples
    did not all run, and a page with no ratio are each a failure. A gate that
    passes on one sample of three -- or on no reference at all -- reports a
    comparison it did not make. Junco found both on 10 December 2026: a real
    run lost a byte-counter sample to a failed browser launch and still exited
    0 at a ratio, and a mocked one-of-three run passed `--max-ratio 1.5`.
    """
    if not rows:
        return ["no page was compared, so the gate has nothing to pass"]
    problems = []
    for row in rows:
        page = row["page"]
        if row["engine_stopped_at_wall_limit"]:
            problems.append(f"{page}: stopped at the engine's wall limit, so there is no page load to compare")
        elif row["ratio"] is None:
            problems.append(f"{page}: no Chromium ratio to gate")
        elif not row["comparison_complete"]:
            problems.append(f"{page}: {row['chromium_failed_samples']} of {row['requested_runs']} "
                            f"Chromium samples failed, so its ratio is over {row['chromium_samples']}")
        elif row["ratio"] > max_ratio:
            problems.append(f"{page}: {row['ratio']:.2f}x Chromium, over the {max_ratio}x limit")
    return problems


def self_test() -> int:
    """The arithmetic and the name-to-file mapping, on fixed values; no engine."""
    failures = []
    if median([3.0, 1.0, 2.0]) != 2.0:
        failures.append("median of three")
    if median([1.0, 4.0, 2.0, 3.0]) != 2.5:
        failures.append("median of four")
    if page_file(Path("/sites"), "pep", "pep-0008/") != Path("/sites/pep/pep-0008/index.html"):
        failures.append("a directory names its index.html")
    if page_file(Path("/sites"), "pep", "pep-0257/") != Path("/sites/pep/pep-0257/index.html"):
        failures.append("the second PEP article names its index.html")
    if page_file(Path("/sites"), "git", "git-add.html") != Path("/sites/git/git-add.html"):
        failures.append("a file keeps its name")
    try:
        manifest = json.loads(SITES_JSON.read_text(encoding="utf-8"))
        frozen = {(page["source"], page["path"]) for page in manifest["pages"]}
        for name, source, path in DEFAULT_PAGES:
            if (source, path) not in frozen:
                failures.append(f"{name}: its source and path are not in the frozen manifest")
    except (OSError, KeyError, TypeError, ValueError) as error:
        failures.append(f"the frozen page manifest could not be checked: {error}")
    if len({page[0] for page in DEFAULT_PAGES}) != len(DEFAULT_PAGES):
        failures.append("default page names are unique")
    if page_url(8000, "git", "git-add.html") != "http://127.0.0.1:8000/git/git-add.html":
        failures.append("url")
    expected = ["--map-origin=http://bench.test=/sites", "--url=http://bench.test/git/git-add.html"]
    if page_args(Path("/sites"), "git", "git-add.html") != expected:
        failures.append("engine arguments")
    full = {"page": "p", "engine_stopped_at_wall_limit": False, "ratio": 1.0,
            "comparison_complete": True, "chromium_failed_samples": 0,
            "requested_runs": 3, "chromium_samples": 3}
    if gate_problems([dict(full)], 1.5):
        failures.append("a complete comparison inside the limit passes")
    if not gate_problems([dict(full, ratio=2.0)], 1.5):
        failures.append("a ratio over the limit fails")
    if not gate_problems([dict(full, comparison_complete=False,
                               chromium_failed_samples=2, chromium_samples=1)], 1.5):
        failures.append("two missing Chromium samples fail the gate")
    if not gate_problems([dict(full, ratio=None, comparison_complete=False, chromium_samples=0)], 1.5):
        failures.append("a page with no ratio fails the gate")
    if not gate_problems([dict(full, engine_stopped_at_wall_limit=True)], 1.5):
        failures.append("a page the wall limit stopped fails the gate")
    if not gate_problems([], 1.5):
        failures.append("a gate over an empty table fails")
    if engine_end("litebird: the page's callbacks were cut off after 400000 callbacks with more "
                  "still due (the count a page is given)") != "cut-off":
        failures.append("a callbacks-cut-off line is read as a page that never yields, not as a wall stop")
    if engine_end("litebird: the page was painted after 1 animation frame(s)") != "cut-off":
        failures.append("a frame-limit line is read as a first frame, not as a wall stop")
    if engine_end("litebird: the event loop was stopped after 10 s of real time") != "wall":
        failures.append("a wall-limit line is read as a wall stop")
    if engine_end("") != "":
        failures.append("a run that ended by itself reads as neither limit")
    steady = parse_steady("Rendered PNG saved to: p.png\nsteady: requested=30 run=30 skipped=0 "
                          "median_ms=1.23 mean_ms=1.35 min_ms=1.1 max_ms=2.0\n")
    if not steady or steady.get("requested") != 30 or steady.get("run") != 30 \
            or steady.get("median_ms") != 1.23 or steady.get("skipped") != 0:
        failures.append("a steady line is read into its fields")
    if parse_steady("Rendered PNG saved to: p.png\n") is not None:
        failures.append("a run without a steady line reads as no steady answer")
    if parse_steady("steady: requested=30 run\n") is not None:
        failures.append("a malformed steady line reads as no steady answer, not as a guessed one")
    if parse_steady("steady: run=30 median_ms=1.23\n") != {"run": 30, "median_ms": 1.23}:
        failures.append("a steady line keeps its integer and float fields apart")
    stages = parse_stages("stages: load_ms=10.5 settle_ms=2.0 style_ms=0.5 layout_ms=1.0 "
                          "display_ms=0.2 raster_ms=1.5 png_ms=3.0\n")
    if not stages or stages.get("layout_ms") != 1.0 or stages.get("png_ms") != 3.0:
        failures.append("a stages line is read into its fields")
    if frame_fps(4.0) != 250.0 or frame_fps(None) is not None or frame_fps(0) is not None:
        failures.append("frames a second is derived from the median, and from nothing else")
    for line in failures:
        print(f"FAIL: {line}", file=sys.stderr)
    if failures:
        return 1
    print("self-test: all checks pass")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("binary", type=Path, nargs="?", help="the engine's binary")
    parser.add_argument("--sites", type=Path, default=ROOT / "build" / "real-pages",
                        help="the captured tree (captured there when it is not)")
    parser.add_argument("--reference-dir", type=Path, default=ROOT / "build" / "reference",
                        help="where Chromium and puppeteer-core are installed")
    parser.add_argument("--runs", type=int, default=3,
                        help="interleaved runs per engine; the median is reported")
    parser.add_argument("--timeout", type=float, default=180.0)
    parser.add_argument("--no-reference", action="store_true", help="do not run Chromium")
    parser.add_argument("--only", nargs="+", help="these pages only")
    parser.add_argument("--out", type=Path, default=ROOT / "build" / "bench-pages",
                        help="where the images and the JSON go")
    parser.add_argument("--json", type=Path, help="write the table here")
    parser.add_argument("--max-ratio", type=float,
                        help="fail when a page is slower than this many times Chromium cold")
    parser.add_argument("--frames", type=int, default=0,
                        help="steady state: run N animation frames past the first, on both "
                             "engines, and report what one more frame costs")
    parser.add_argument("--self-test", action="store_true", help="check the arithmetic only")
    args = parser.parse_args()

    if args.self_test:
        return self_test()
    if args.runs < 1:
        parser.error("--runs must be at least 1: a run with no samples compares nothing")
    if args.frames < 0:
        parser.error("--frames must be 0 (off) or the count of frames a steady run takes")
    if not args.binary:
        parser.error("a binary is required (or --self-test)")

    touches_sites = captures(args.sites)
    if touches_sites:
        print(touches_sites, file=sys.stderr)
        return 1

    pages = [p for p in DEFAULT_PAGES if not args.only or p[0] in args.only]
    if not pages:
        print("no page matches --only", file=sys.stderr)
        return 1

    reference = None
    node = shutil.which("node")
    if not args.no_reference:
        if node:
            version = reference_version(args.reference_dir)
            if version:
                reference = args.reference_dir
                print(f"reference: Chromium {version} ({args.reference_dir})", file=sys.stderr)
            else:
                print("note: the reference browser is not available; ratios are not reported",
                      file=sys.stderr)
        else:
            print("note: node is not installed; ratios are not reported", file=sys.stderr)

    if args.max_ratio is not None and not reference:
        print("error: --max-ratio asks for a comparison, and the reference engine is not available; "
              "a gate is not run on no data", file=sys.stderr)
        return 1

    server = port = None
    if reference:
        server, port = serve(args.sites)

    binary = str(args.binary.resolve())
    args.out.mkdir(parents=True, exist_ok=True)

    # The floor: a nearly empty page, so a reader can take the process start and
    # the PNG write out of the engine's number.
    blank = args.out / "blank.html"
    blank.write_text("<!doctype html><body><p>x</p></body>\n")
    floors = []
    for _ in range(3):
        elapsed, status, _, _ = timed([binary, "--render-png", str(args.out / "blank.png"), str(blank)],
                                      ROOT, args.timeout)
        if status == 0:
            floors.append(elapsed)
    floor = median(floors) if floors else float("nan")

    rows = []
    failures = []
    steady_on = args.frames > 0
    header = (f"{'page':14} {'html':>9} {'engine':>10} {'chromium':>10} {'ratio':>8} {'warm':>10} {'png':>10}")
    if steady_on:
        header += f" {'frame':>9} {'c-frame':>9} {'fps':>7}"
    print(header)
    try:
        for name, source, path in pages:
            page = page_file(args.sites, source, path)
            if not page.is_file():
                failures.append(f"{name}: {page} is not in the capture")
                continue
            html_bytes = page.stat().st_size
            own_runs, ref_runs = [], []
            ref_failed = 0
            stopped = False
            cut_off = False
            steady_lines = []
            static_steady = None
            stage_lines = []
            c_frame_costs = []
            c_frame_paces = []
            for _ in range(args.runs):
                engine_argv = [binary, *page_args(args.sites, source, path),
                               "--render-png", str(args.out / f"{name}.png"), str(page)]
                if steady_on:
                    engine_argv += [f"--frames={args.frames}", "--stages"]
                elapsed, status, err, out = timed(engine_argv, ROOT, args.timeout)
                if status != 0:
                    failures.append(f"{name}: the engine exited {status}")
                    own_runs = []
                    break
                # A page whose timers are still running when the engine's own
                # wall limit ends them has not finished the same work Chromium
                # was asked for (a load event and a screenshot), so its
                # milliseconds are reported and its ratio is not: 10 s is the
                # limit, not the page.
                end = engine_end(err)
                stopped = stopped or end == "wall"
                cut_off = cut_off or end == "cut-off"
                own_runs.append(elapsed)
                if steady_on:
                    steady = parse_steady(out)
                    if steady is None:
                        failures.append(f"{name}: the engine printed no steady line for --frames={args.frames}")
                    elif steady.get("run", 0) > 0:
                        # A page that animates: the line carries the medians.
                        steady_lines.append(steady)
                    else:
                        # A static page schedules no frame past the first;
                        # nothing is invented for it.
                        static_steady = steady
                    stages = parse_stages(out)
                    if stages:
                        stage_lines.append(stages)
                if reference:
                    got = chromium_run(node, reference, page_url(port, source, path),
                                       1, args.out, name, False, args.timeout, args.frames)
                    if got:
                        ref_runs.append(got["median_ms"] / 1000.0)
                        if steady_on and got.get("steady"):
                            c_frame_costs.append(got["steady"]["cost_median_ms"])
                            c_frame_paces.append(got["steady"]["pace_median_ms"])
                    else:
                        ref_failed += 1
            if not own_runs:
                continue
            if ref_failed:
                print(f"  note: {name}: {ref_failed} of {args.runs} Chromium samples did not run; "
                      f"its comparison is incomplete", file=sys.stderr)
            own = median(own_runs)
            cold = median(ref_runs) if ref_runs and not stopped else None
            complete = (bool(reference) and not stopped and ref_failed == 0
                        and len(ref_runs) == args.runs)
            warm = None
            warm_failed = False
            if reference and not stopped:
                # One browser, a fresh page per run: what a second page costs a
                # browser that is already up. Reported for context, never used
                # as the ratio, because the engine has no warm mode to compare.
                got = chromium_run(node, reference, page_url(port, source, path),
                                   args.runs, args.out, name, True, args.timeout, args.frames)
                if got:
                    warm = got["median_ms"] / 1000.0
                else:
                    warm_failed = True
                    print(f"  note: {name}: the warm Chromium run failed; it is context and no "
                          f"ratio uses it", file=sys.stderr)
            png = args.out / f"{name}.png"
            png_bytes = png.stat().st_size if png.is_file() else 0
            ratio = (own / cold) if cold else None
            # The steady answer is a median of per-run medians: each run's
            # steady line already folds its N frames into a median, and the
            # runs are the samples the rest of the table reports.
            engine_frame = (median([s["median_ms"] for s in steady_lines])
                            if steady_lines else None)
            engine_stage = None
            if stage_lines:
                keys = sorted(stage_lines[0])
                engine_stage = {k: median([s[k] for s in stage_lines if k in s])
                                for k in keys}
            c_frame = (median([v for v in c_frame_costs if isinstance(v, (int, float))])
                       if any(isinstance(v, (int, float)) for v in c_frame_costs) else None)
            c_pace = (median([v for v in c_frame_paces if isinstance(v, (int, float))])
                      if any(isinstance(v, (int, float)) for v in c_frame_paces) else None)
            steady_run = steady_lines[0].get("run", 0) if steady_lines else 0
            steady_skipped = (steady_lines[0].get("skipped", 0) if steady_lines
                              else (static_steady or {}).get("skipped", args.frames) if steady_on
                              else 0)
            rows.append({"page": name, "source": source, "path": path, "html_bytes": html_bytes,
                         "engine_seconds": own, "engine_runs": own_runs,
                         "engine_stopped_at_wall_limit": stopped,
                         "engine_callbacks_cut_off": cut_off,
                         "requested_runs": args.runs, "chromium_samples": len(ref_runs),
                         "chromium_failed_samples": ref_failed, "comparison_complete": complete,
                         "chromium_warm_failed": warm_failed,
                         "chromium_seconds": cold, "chromium_warm_seconds": warm,
                         "ratio": ratio, "png_bytes": png_bytes,
                         "steady_frames_requested": args.frames if steady_on else 0,
                         "steady_frames_run": steady_run,
                         "steady_frames_skipped": steady_skipped,
                         "engine_frame_median_ms": engine_frame,
                         "engine_frame_fps": frame_fps(engine_frame),
                         "engine_stage_medians_ms": engine_stage,
                         "chromium_frame_cost_ms": c_frame,
                         "chromium_frame_pace_ms": c_pace,
                         "chromium_frame_fps": frame_fps(c_pace)})
            printed_cold = f"{cold * 1000:9.1f}ms" if cold else f"{'-':>10}"
            if stopped:
                printed_ratio = f"{'stopped':>8}"
            elif ratio is None:
                printed_ratio = f"{'-':>8}"
            else:
                printed_ratio = f"{ratio:7.2f}x" + ("" if complete else "*")
            printed_warm = f"{warm * 1000:9.1f}ms" if warm else f"{'-':>10}"
            line = (f"{name:14} {html_bytes:9d} {own * 1000:9.1f}ms "
                    f"{printed_cold} {printed_ratio} {printed_warm} {png_bytes:10d}")
            if steady_on:
                line += (f" {engine_frame:8.2f}ms" if engine_frame else f"{'-':>9}")
                line += (f" {c_frame:8.2f}ms" if c_frame else f"{'-':>9}")
                line += (f" {row_fps:>7.1f}" if (row_fps := frame_fps(engine_frame)) else f"{'-':>7}")
            print(line)
    finally:
        if server:
            server.shutdown()
            server.server_close()

    if rows:
        own_total = sum(r["engine_seconds"] for r in rows)
        print(f"\n{'total':14} {sum(r['html_bytes'] for r in rows):9d} {own_total * 1000:9.1f}ms")
        print(f"engine floor (a one-paragraph page): {floor * 1000:.1f}ms")
        ratios = [r["ratio"] for r in rows if r["ratio"]]
        if ratios:
            print(f"ratio to Chromium cold: median {median(ratios):.2f}x, worst {max(ratios):.2f}x")
        stopped = [r["page"] for r in rows if r["engine_stopped_at_wall_limit"]]
        if stopped:
            print(f"not compared (the engine's 10 s wall limit stopped them): {', '.join(stopped)}")
        cut_off = [r["page"] for r in rows if r["engine_callbacks_cut_off"]]
        if cut_off:
            print(f"painted at the first frame it reached, the animation not run further: {', '.join(cut_off)}")
        partial = [r for r in rows if r["ratio"] and not r["comparison_complete"]]
        if partial:
            print(f"* the ratio is over fewer than the {args.runs} Chromium samples asked for")
        warms = [r["chromium_warm_seconds"] for r in rows if r["chromium_warm_seconds"]]
        if warms:
            print(f"Chromium warm (one page in a browser already up): median {median(warms) * 1000:.1f}ms")
        untouched = [r for r in rows if r["chromium_warm_seconds"] and
                     r["chromium_warm_seconds"] < r["chromium_seconds"]]
        if untouched:
            print("  the difference between cold and warm is the browser's start-up, not the page's work")
        if steady_on:
            animated = [r for r in rows if r["engine_frame_median_ms"]]
            if animated:
                print(f"steady state over {args.frames} frames past the first: the engine's frame is "
                      f"the page's callbacks, then style, layout, display list and raster (no PNG write); "
                      f"Chromium's is the page's own work inside its requestAnimationFrame callbacks")
                for r in animated:
                    stages = r.get("engine_stage_medians_ms") or {}
                    stage_text = ", ".join(f"{k}={v:.2f}" for k, v in sorted(stages.items())) if stages else ""
                    c_cost = r.get("chromium_frame_cost_ms")
                    c_fps = r.get("chromium_frame_fps")
                    print(f"  {r['page']:14} engine frame {r['engine_frame_median_ms']:.2f}ms "
                          f"({r['engine_frame_fps']} a second, derived) "
                          + (f"chromium frame {c_cost:.2f}ms "
                             f"({c_fps} a second, its display's pace)" if c_cost else "chromium frame not compared")
                          + (f"; stages: {stage_text}" if stage_text else ""))
            else:
                print(f"steady state: no page of the set scheduled a frame past the first "
                      f"(the set is four static pages, and both games' first frames predate their loops)")
            statics = [r["page"] for r in rows if not r["engine_frame_median_ms"]]
            if statics:
                print(f"  no frame cost reported for: {', '.join(statics)} (the page schedules "
                      f"no animation frame; nothing is invented for it)")

    if args.max_ratio is not None:
        failures.extend(gate_problems(rows, args.max_ratio))

    if args.json:
        args.json.write_text(json.dumps({"floor_seconds": floor, "pages": rows}, indent=2) + "\n")

    if failures:
        print("\nFAILED:", file=sys.stderr)
        for line in failures:
            print(f"  {line}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
