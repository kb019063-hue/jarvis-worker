# Phase 1049: a page that animates is painted at its first frame

## What was wrong

Three things in the settle, each found after the mend before it.

**The settle could not end a page that never went quiet.** `litebird` renders
a page by running its callbacks until it is idle or until a 16 ms *budget* of
loop time is spent, then painting. That budget was charged only for the time
the loop **skipped** forward to the next timer. A frame that draws for 38 ms
and re-arms `requestAnimationFrame` for 16 ms leaves the next frame already
due, so the loop skipped nothing, spent no budget, and ran to its
100,000-callback cap or the 10 s wall limit. Hextris did exactly that:
**10,303.3 ms** of wall limit printed as a page load, in finding 1030's table.

**The first mend charged the budget against real time, and that cut finite
work.** Stopping a page after 16 ms of real settling paints a page whose
callbacks have already taken 16 ms with work still due at once: a chain of
zero-delay timeouts, a `MessageChannel` slice, a `postMessage` to itself. The
landing session measured it on 22 everyday pages (Lander, 11 December): **8 of
them lost**, and on 4 of the 8 the answer was not the same twice.

**The second mend counted the turns, and that cut finite work as well.** With
the limit at 1,024 turns of work that was due at once, a chain of 1,500
`MessageChannel` turns (or 1,500 `postMessage`s to self) was cut and the page
painted empty, where the browser and `main` end it in a few milliseconds; and a
page that waits 30 ms by asking the clock in a loop of zero-delay timeouts
spent its 1,024 turns in about a millisecond and painted before it had waited
anything. The same mend had moved the timers onto a clock that stood still
while a script ran, so a 5 ms timer set before 30 ms of slow script ran *after*
a 1 ms timer set after it: `b1 a5` for the browser's `a5 b1`.

## What changed

1. **The budget is skipped time.** It is charged for the loop time the settle
   spent waiting (`skip_time`), never for time a callback spent running: a
   38 ms frame cannot eat the 16 ms a page gets to settle, and a slow machine
   settles to the same place as a fast one.
2. **A timer's due time is real.** `set_timeout` and `set_interval` schedule on
   `steady_clock::now()` plus however far the loop has skipped
   (`clock_skew()`). Waiting moves a timer's due time; a callback's own
   duration does not, but real time passing does — so `setTimeout(a5, 5);
   burn(30); setTimeout(b1, 1)` is `a5 b1`.
3. **A zero-delay timeout is the immediate queue.** It is ahead of a delayed
   timer that has come due while a script ran, the order a browser gives:
   `b0 a10`, and `c a b` for equal 4 ms delays set either side of a slow
   script. Zero-delay timeouts keep the order they were set in.
4. **A frame is a timer of its own kind**, and counted:
   `EventLoop::set_animation_frame`, `animation_frames_run()`, and `max_frames`
   in `run_until_idle`. The paint path gives a page **one** frame; after that a
   frame callback is not pending work, so an endless animation stops keeping
   the loop alive, at the same frame on every machine.
5. **Work that is always due at once takes both 20,000 turns and 250 ms** to
   be stopped. A page that waits 30 ms by polling the clock runs tens of
   thousands of turns in a few milliseconds; a page waiting on a slow fetch
   runs a few turns in hundreds of milliseconds; a page that ends in either
   way must not be cut, and only a page that never ends does both. Both of the
   single limits were tried and each cut a real page: 40,000 turns inside
   20 ms on the CI runner (a suite's poll of the clock), 250 ms on
   `verify-worker-terminal-error-safety`'s page (twelve 25 ms fetches in
   zero-delay timeouts). `--run-script` and `--run-js` pass neither limit and
   behave as they did.
6. **The lines on standard error say which limit ended the settle** — the wall
   limit as before, "the page was painted after N animation frame(s)", or "the
   callbacks were cut off after 20000 turns and 250 ms of work that was always
   due at once".
   `tools/bench/bench_pages.py` reads them apart: a wall stop is still a page
   that was not opened and gets no ratio; a cut-off gets its ratio and is named
   under the table.

## What it is worth

**The landing session's 28 new pages** (`settle2`, `--dump-dom`, six runs each,
Chromium 158, `main` `f5b9dbd`):

| | pages that agree with the browser | pages that differ | pages lost | answers that vary between runs |
| :--- | ---: | ---: | ---: | ---: |
| `main` | 20 | 8 | 0 | 0 |
| the head before this one (`aa147ff`) | 20 | 8 | 5 | 0 |
| this phase | **25** | **3** | **0** | **0** |

The three that still differ are wrong on `main` too and are not this phase's: a
16 ms timer painted before the 17 ms timer behind it (the settle budget is 16),
an interval of 4 ms five times over (the same), and a frame that asks a frame
from inside a zero-delay timeout (one frame, by the rule above). What this
phase mends is everything the previous head lost: `message-channel-1500-turns`
and `post-message-to-self-1500-turns` (`done 1500`), the two
`poll-the-clock-…-30ms` pages (`done`), and
`timer-of-5ms-then-slow-sync-then-a-1ms-timer` (`a5 b1`). The five the first
counted mend had already mended stay mended: `b0 a10`, `slow b0 a10`,
`slow t0 t1 t2`, `slow done`, `c a b`.

**The 22 pages of the round before**, unchanged: `main` 18 agree with the
browser, this 19, 0 vary between runs. The one mended is
`slow-timeout-then-a-1ms-timeout` (`slow done` where `main` says `slow`); the
three wrong on both are a picture's `load`, a 100 ms timer outside the budget,
and a second animation frame. As pictures (three runs each): `main` 18 of 22,
this 19 of 22.

**The endless shapes.** A page that logs and re-arms a zero-delay timeout
forever: `main` stops it at the 10 s wall limit (5.6–6.0 s on this machine,
10.15 s on the one that measured finding 1030); this phase stops it at
**20,001 turns in 0.66–0.72 s** — the same answer in every run — and says so. A
page whose animation frame burns 1 ms was already fine on `main` (the frame
re-arms 15 ms into the future); the one that was not is a frame that outlives
its interval.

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
four runs). Both `hextris` and `2048` are named under the table as painted at
their first frame — `2048` always was on `main`, its frame being one inside the
budget.

The honest limit of that 0.29× is unchanged from finding 1030: our Hextris
frame is the title screen *before* its intro has finished (the wordmark is
fainter; "Play!" is not drawn), Chromium's is taken after the load event, and
Chromium's number is mostly its own start-up (warm median 160.2 ms).

## What is still open

A page that animates is timed to its first frame and no further: there is no
steady-state measurement (frames per second, the cost of one more frame) and no
flag for a number of frames. The turn-and-time pair is a guess at where an
endless page should stop: a finite page that needed more than 20,000 turns of
always-due work *and* 250 ms of it would be cut too, and nothing in the engine
can tell that page from one that never ends. A picture's `load` before the
budget, a timer beyond the
budget, and a second frame are still not waited for — on `main` as here. A
per-stage split (parse, style, layout, paint, PNG) would say where a page's
milliseconds go. There is no CI gate on the ratios.

## Reproduce

```
make -j2 all
python3 tools/real_pages/capture.py build/real-pages
python3 tools/bench/bench_pages.py build/litebird --sites build/real-pages --runs 3 --only hextris
```

prints `hextris 11710 295.3ms 1019.0ms 0.29x` and "painted at the first frame it
reached, the animation not run further: hextris"; three runs write one PNG.
`make suite SUITE=tests/suites/1049-a-page-that-animates-is-painted-at-its-first-frame.cpp`
checks the limits and the timer order without an engine: one frame whatever the
machine, zero-delay work behind that frame kept, a chain of 1,500 turns
finished, a poll of the clock in zero-delay timeouts finished, an endless chain
cut at exactly the turn it was given, well before the wall limit, a 100 ms
timer not run, and `a5 b1`, `b0 a10`, `c a b`.
