# A page that animates spends the wall limit before its first frame

## What was wrong

Two things, one that hid the other.

**No target measured a page.** `tools/bench/` had a script
(`bench_js_core.py`), float placement (`bench_sized_floats.py`), inline styles
(`bench_shared_style.py`), CSS whitespace (`bench_css_whitespace.py`), the
tokenizer's attributes and the string type. `ROADMAP.md`'s "real pages" wave
had no end-to-end number at all: what a page costs from its first byte to a
painted frame was the sum of stages nobody had summed, and the real-pages lane
measures interaction and pixels, not time.

**The first page it timed did not finish.** With the benchmark written, the
first full run gave Hextris **10,315.1 ms** against Chromium's 1,236.0 ms and
printed it as an **8.35×** page load. The engine had not loaded a page for ten
seconds: it had run to its own wall limit. The CLI says so on standard error,
and exits **0**:

```
litebird: the event loop was stopped after 10 s of real time with callbacks still due (--wall-limit=SECONDS allows more)
```

Hextris schedules `requestAnimationFrame` continuously, so the loop has
callbacks due forever and never goes quiet. Chromium was asked for the load
event and a screenshot, which it gave in about 1.2 s; the engine was asked for
the same and gave the ten-second limit. A ratio between those two numbers is
not a comparison of anything, and the tool reported it as one because the
engine's exit status was 0 — the same reason a "page that reported nothing"
looked like a pass before the wall limit was written down (AGENTS.md, "What has
gone wrong").

## What changed

`tools/bench/bench_pages.py` reads that line and marks the page `stopped`: its
milliseconds are printed, its ratio is withheld, it is excluded from the median
and the total, and a closing line names it. On the tree of `a65a8f5f` the same
run gives five static pages cold at **0.11–0.46× Chromium** (the engine's floor
is 26.6 ms against Chromium's cold 329–603 ms, most of which is the browser's
start-up: its warm median is 152.0 ms) and Hextris `stopped` at **10,303.3 ms**.

That the static pages come out faster cold is not a claim that the engine does
the same work: `tools/real_pages/` records 0 exact matches in 19 comparable
frames, and the 2048 frame this benchmark writes and Chromium's both show an
empty board, so the two engines are being timed on what they paint, not on
whether it is the same paint. A fast frame that is missing content is not a
faster page.

## What is still open

The CLI has no way to paint the first frame and return while timers are still
due, so a page like Hextris cannot be timed end to end at all — the 10 s is the
limit, not the page. `--wall-limit` only moves the ceiling. The benchmark
reports a whole and a floor; a per-stage split would say where a page's
milliseconds go, and today nothing does.

## Reproduce

```
python3 tools/real_pages/capture.py /tmp/real-sites
python3 tools/bench/bench_pages.py build/litebird --sites /tmp/real-sites --runs 3 --only hextris
```

prints `stopped` and the wall-limit line in the engine's own words; without the
`stopped` detection it printed `8.35x`.
