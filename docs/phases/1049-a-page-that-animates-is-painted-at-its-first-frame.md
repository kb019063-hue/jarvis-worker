# Phase 1049: a page that animates is painted at its first frame

## What was wrong

The one-shot host settles a page before it paints it: the page's timers,
microtasks and animation frames run on a loop whose clock can jump forward,
and `--virtual-time-budget=MS` (16 ms, one frame, by default) is what bounds
that settling. `EventLoop::run_until_idle` spent that budget on the time it
**skipped** — and only on that. A callback that takes longer than the delay it
was scheduled with leaves the next one due the moment it ends, so the loop
found `wait == 0`, skipped nothing, and asked again. The budget never
expended, `spent + wait > budget` was never reached, and the loop ran to its
100,000-callback cap or to the 10 s wall limit.

Hextris does exactly that: its frame callback re-arms with
`requestAnimationFrame` before it draws, and drawing it takes ~38 ms on this
machine against the 16 ms it asked for. So the engine spent ten seconds
loading a page whose first frame was ready in a fraction of that — 10,303.3 ms
in finding 1030's table, ten seconds of *limit* printed as a page load, with
`stopped` the only thing that kept the ratio out of the report.

[finding 1030](../findings/1030-a-page-that-animates-spends-the-wall-limit.md)
wrote the half that could be seen without changing the engine: the benchmark
now withholds a ratio it cannot stand behind. This phase is the engine half.

## What changed

`src/js/EventLoop.cpp`: `run_until_idle` measures the budget against the time
the loop has spent, not against the time it has skipped. The check is taken
before the "more work is due right now" branch, so a callback that outlives
its own delay spends budget like any other. Waiting still spends it: a page
whose next timer is 200 ms away still ends the settle at 16 ms.

`src/main.cpp`: the two limits now say different things. The wall limit keeps
its line ("the event loop was stopped after 10 s of real time …"); a budget
that ends the page with work still due says so instead — "the page's callbacks
were cut off after 16 ms of virtual time with work still due; what was painted
is the frame it had reached". Both are printed only when a callback was due at
the moment of the stop, so a page with a timer five seconds out says nothing:
that is the budget working as designed.

`tools/bench/bench_pages.py` reads the two apart. A wall stop is still a page
that was not opened and gets no ratio; a cut-off is a page that animates, gets
its ratio, and is named under the table as painted at the first frame it
reached. Two self-test checks pin the reading (15 in all, `--self-test`).

## The numbers

`python3 tools/real_pages/capture.py /tmp/real-sites`, then
`python3 tools/bench/bench_pages.py build/litebird --sites /tmp/real-sites --runs 3`,
on the tree of this pull request, Chromium 158.0.0, 2 vCPU, 800×600,
medians of three interleaved runs:

| page | HTML | engine | Chromium cold | ratio | Chromium warm |
| :--- | ---: | ---: | ---: | ---: | ---: |
| `pep-0008` | 121,592 B | 272.7 ms | 587.4 ms | 0.46× | 182.1 ms |
| `git-add` | 54,503 B | 143.1 ms | 320.6 ms | 0.45× | 150.2 ms |
| `byte-counter` | 1,202 B | 67.3 ms | 470.3 ms | 0.14× | 147.6 ms |
| `2048` | 3,988 B | 44.2 ms | 403.4 ms | 0.11× | 171.4 ms |
| `hextris` | 11,710 B | **349.8 ms** | 1,257.0 ms | **0.28×** | 710.5 ms |
| `punycode` | 992 B | 68.6 ms | 378.9 ms | 0.18× | 134.4 ms |

Total **945.7 ms** over six pages, engine floor (a one-paragraph page through
the same command) **24.4 ms**, median ratio **0.23×**, worst **0.46×**,
Chromium warm median **160.8 ms**. Hextris's engine runs were 347.0, 349.8 and
401.6 ms; three runs of the same page through the same command are
byte-identical PNGs (md5 `77a32c8c…` each time), so the frame that is timed is
one frame and not whichever one it happened to reach.

A second sample of three runs on the same tree, taken on a busier machine,
moved every millisecond up by about a tenth and left the ratios where they
were: Hextris **400.6 ms** against **1,431.2 ms**, **0.28×** again; median
**0.23×**, worst **0.47×**; floor 28.0 ms.

Two things are honest about that 0.28× and belong beside it:

- **Our frame is earlier in the page's own intro.** Both engines paint the
  Hextris title screen — the wordmark, the hexagon, `HIGH SCORE 0`, the
  badges — and ours has the wordmark fainter and no "Play!" under the hexagon,
  because it is the first frame and Chromium's screenshot is taken after the
  load event, several frames later. The two are not the same paint;
  `tools/real_pages/` records 0 exact matches in 19 comparable frames.
- **Chromium's number is mostly Chromium.** It starts a browser per run: its
  warm median over these pages is 160.8 ms, and Hextris's 710.5 ms warm is the
  page's own start-up (jQuery, sound, its own layout) plus the screenshot. The
  engine's 349.8 ms includes its 24.4 ms floor. The ratio is a like-for-like
  measure of *opening a page in a fresh process*, which is what the target
  times; it is not a measure of either engine's JavaScript.

## What is still open

Hextris is now timed, but a page that animates is still timed only to its
first frame: a benchmark of *steady-state* animation (frames per second, the
cost of one more frame) does not exist, and `--paint-first-frame` is not a
mode of its own — the budget is what stops the page, so `--virtual-time-budget`
is both the settle time and the paint deadline. A per-stage split (parse,
style, layout, paint, PNG) would say which part of a page's milliseconds is
which; today the target reports the whole and the floor. There is still no CI
gate on the ratios.

## Reproduce

```
make -j2 all
python3 tools/real_pages/capture.py /tmp/real-sites
python3 tools/bench/bench_pages.py build/litebird --sites /tmp/real-sites --runs 3 --only hextris
```

prints `hextris 11710 349.8ms 1257.0ms 0.28x` and, under the table, "painted at
the first frame it reached, with callbacks still due: hextris". On `main`
before this phase the same command prints `stopped` and the engine's wall-limit
line after **10,303.3 ms**. The suite,
`make suite SUITE=tests/suites/1049-a-page-that-animates-is-painted-at-its-first-frame.cpp`,
fails on `main` at `executed >= 1 && executed <= 3` and passes here.
