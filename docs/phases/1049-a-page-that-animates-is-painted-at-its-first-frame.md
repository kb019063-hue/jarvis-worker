# Phase 1049: a page that animates is painted at its first frame

## What was wrong

Two things in the settle, and the second was found by the landing session
after the first fix.

**The settle could not end a page that never went quiet.** `litebird` renders
a page by running its callbacks until it is idle or until a 16 ms *budget* of
loop time is spent, then painting. That budget was charged only for the time
the loop **skipped** forward to the next timer. A frame that draws for 38 ms
and re-arms `requestAnimationFrame` for 16 ms leaves the next frame already
due (real time has passed it), so the loop skipped nothing, spent no budget,
and ran to its 100,000-callback cap or the 10 s wall limit. Hextris did
exactly that: **10,303.3 ms** of wall limit printed as a page load, in finding
1030's table.

**The first mend charged the budget against real time, and that cut finite
work.** Stopping a page after 16 ms of real settling paints a page whose
callbacks have already taken 16 ms with work still due at once: a chain of
zero-delay timeouts, a `MessageChannel` slice, a `postMessage` to itself. The
landing session measured it on 22 everyday pages (Lander, 11 December): **8 of
them lost** — `timeout-chain-of-30-each-3ms` painted at `0 1 2` where the
browser and `main` had `0 … 29 done`, `slow-first-frame-then-a-zero-timeout`
painted as `frame` without its `done`, and so on — and on **4 of the 8 the
answer was not the same twice** (`0 1`, `0 1 2`, `0 1 2 3` for one page),
because how far a page gets in 16 ms of real time depends on the machine. A
reference picture of such a page would pass and fail by turns.

## What changed

The settle is now **counted, never timed**, and the loop's timers run on a
clock that real time cannot move.

1. **`EventLoop::schedule_now()`**: the clock timers are scheduled and
   compared on. It is the real clock, except in a one-shot host that skips
   time (`set_time_skipping`, which `--render-png`, `--dump-dom`,
   `--run-script` and `--run-js` all set), where it starts where the loop did
   and moves only by `skip_time`. A callback's own duration therefore cannot
   make the next timer overdue. `now()` — what `performance.now()`,
   `Date` and the `requestAnimationFrame` timestamp read — stays real, so
   `burn(ms)` burns.
2. **A frame is a timer of its own kind.** `requestAnimationFrame` schedules
   through `EventLoop::set_animation_frame`, and `turn()` counts those
   callbacks apart (`animation_frames_run()`). `run_until_idle` takes
   `max_frames`: once a page has had them, a frame callback is no longer work,
   so an animation that never ends stops being the reason the loop stays. Work
   that is due at once — a zero-delay timeout, a `MessageChannel` slice — is
   still work and still runs, as it does in a browser.
3. **`max_rounds_at_once`**: how many turns of work that is due at once may
   run with the loop's clock not moving. A page that only ever re-arms itself
   at zero delay stops there instead of at the wall limit: 1,024 turns, the
   same on every machine.
4. The paint path passes `1` frame and `1,024` turns; `--run-script` and
   `--run-js` pass neither and behave as they did.
5. **The lines on standard error say which limit ended the settle** — the wall
   limit as before, "the page was painted after N animation frame(s)", or
   "the callbacks were cut off after 1024 turns of work that was due at once".
   `tools/bench/bench_pages.py` reads them apart: a wall stop is still a page
   that was not opened and gets no ratio; a counted stop gets its ratio and is
   named under the table.

## What it is worth

**The 22 pages Lander generated, by `--dump-dom` (six runs each).** The
browser is Chromium 158; `main` is `10e357f3`.

| | pages that agree with the browser | pages that differ | answers that vary between runs |
| :--- | ---: | ---: | ---: |
| `main` | 18 | 4 | 1 |
| this phase | 19 | 3 | 0 |
| the first, real-time mend | 14 | 8 | 4 |

The three that still differ — a picture's `load` in `#log`, a 100 ms timer (both
outside the 16 ms budget), and a second animation frame — are wrong on `main`
too, and are not this phase's. The phase **mends one page `main` had wrong**:
`slow-timeout-then-a-1ms-timeout` says `slow done` where `main` says `slow`,
because a 1 ms timer set after a 40 ms callback is now 1 ms away in loop time
rather than 40 ms in the past.

**The pictures**: each page rendered by `--render-png` against the same page
with its `#log` written out and no script, three runs. `main` agrees on 18 of
22, this phase on 19, with the same three left over.

**The endless shapes.** A page that logs and re-arms a zero-delay timeout
forever: `main` stops it at the 10 s wall limit, **10.15 s**, with three
different answers in three runs; this phase stops it after **1.06 s** at 1,024
turns, one answer in six runs, and says so. A page whose animation frame burns
1 ms was already fine on `main` (the frame re-arms 15 ms into the future); the
one that was not is a frame that outlives its interval.

**The pages of `make bench-pages`**, medians of three interleaved runs on this
tree, Chromium 158.0.0, 800×600:

| page | engine | Chromium cold | ratio | warm |
| :--- | ---: | ---: | ---: | ---: |
| `pep-0008` | 224.6 ms | 511.2 ms | 0.44× | 193.3 ms |
| `git-add` | 130.6 ms | 312.7 ms | 0.42× | 132.7 ms |
| `byte-counter` | 57.0 ms | 427.4 ms | 0.13× | 134.6 ms |
| `2048` | 41.4 ms | 364.2 ms | 0.11× | 185.9 ms |
| `hextris` | **295.3 ms** | 1,019.0 ms | **0.29×** | 602.1 ms |
| `punycode` | 63.1 ms | 356.4 ms | 0.18× | 131.6 ms |

Total **812.0 ms** over six pages, floor **25.5 ms**, median **0.23×**, worst
**0.44×**. Hextris's PNG is byte-identical across runs (md5 `77a32c8c…`,
four runs); so are the two endless pages' answers. Both `hextris` and `2048`
are named under the table as painted at their first frame — `2048` always was
on `main`, its frame being one inside the budget.

The honest limit of that 0.29× is unchanged from finding 1030: our Hextris
frame is the title screen *before* its intro has finished (the wordmark is
fainter; "Play!" is not drawn), Chromium's is taken after the load event, and
Chromium's number is mostly its own start-up (warm median 160.2 ms).

## What is still open

A page that animates is timed to its first frame and no further: there is no
steady-state measurement (frames per second, the cost of one more frame) and no
flag for a number of frames. A picture's `load` before the budget, a timer
beyond the budget, and a second frame are still not waited for — on `main` as
here. A per-stage split (parse, style, layout, paint, PNG) would say where a
page's milliseconds go. There is no CI gate on the ratios.

## Reproduce

```
make -j2 all
python3 tools/real_pages/capture.py build/real-pages
python3 tools/bench/bench_pages.py build/litebird --sites build/real-pages --runs 3 --only hextris
```

prints `hextris 11710 295.3ms 1019.0ms 0.29x` and "painted at the first frame it
reached, the animation not run further: hextris"; three runs write one PNG.
`make suite SUITE=tests/suites/1049-a-page-that-animates-is-painted-at-its-first-frame.cpp`
checks the counted limits without an engine: one frame whatever the machine,
zero-delay work behind that frame kept, 40 turns of chain finished, an endless
chain stopped at the same turn twice, and a 100 ms timer still not run.
