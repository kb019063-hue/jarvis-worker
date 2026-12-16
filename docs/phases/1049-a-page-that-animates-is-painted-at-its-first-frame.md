# Phase 1049: a page that animates is painted at its first frame

## What was wrong

Four things in the settle, each found after the mend before it.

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

**The third mend took both a count and real time, and still cut finite work.**
"Never yields" was read as "runs 20,000 turns of work that is always due at once
*and* takes 250 ms doing it", on the argument that a page polling the clock runs
many turns and little time while a page waiting on a fetch runs few turns and
much time. Lander measured it on 41 pages made for the purpose: **11 were lost**,
every one a page that ends, in the browser and on `main`, in 0.28–2.15 s — and
worse beside a build (16 lost). A count below `main`'s is a count that cuts a
page `main` finishes, whatever second condition is put beside it.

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
   the loop alive, at the same frame on every machine. **A frame is every
   callback the page asked for before it**, not one callback: two
   `requestAnimationFrame`s, ten in a loop, one from a script and one from a
   `load` handler are each one frame and all of their callbacks run, as in a
   browser and on `main`. What a callback asks for *during* its frame is the
   next frame, which the budget of one leaves out (as `main` does). The first
   mend counted callbacks, and Lander's `settle4` caught it: 13 of 18 pages
   lost, `f1` where the browser gave `f1 f2`.
5. **Nothing is cut below what `main` gives a page.** The count of callbacks a
   settle may run is `main`'s 100,000 four times over (400,000), and there is
   no second limit: one number to be stopped by, one line to say so. The
   tighter cuts tried before this one each lost pages that end — 1,024 turns
   lost a 1,500-turn chain, 250 ms lost twelve 25 ms fetches, and a pair of
   20,000 turns and 250 ms lost 11 of Lander's 41 pages, every one of them a
   page `main` finishes in 0.3–2.2 s: a poll of the clock for 300 or 600 ms by
   message channel, by `postMessage` or by promise and a zero timeout, a message
   channel 60,000 or 99,000 deep, a `postMessage` 41,000 deep, and three queues
   of 25,000 or 60,000 pieces of work. Four times `main`'s count is what those
   pages need: a poll of the clock for a second runs about 100,000 callbacks
   here and up to twice that on a slower machine, and a page that never yields
   is stopped at 400,000 in 0.5–3.5 s.
6. **The line on standard error says which limit ended the settle** — the wall
   limit as before, "the page was painted after N animation frame(s)", or
   "the page's callbacks were cut off after 400,000 callbacks with more still
   due (the count a page is given)". The count, not a pair of numbers, because
   the count is what ended the loop, and the previous line said "20000 turns
   and 250 ms" even when the callbacks' own cap was what stopped it.
   `tools/bench/bench_pages.py` reads them apart: a wall stop is still a page
   that was not opened and gets no ratio; a cut-off gets its ratio and is named
   under the table.

## What it is worth

**The landing session's `settle4`, 18 pages made for this** (`--dump-dom`,
Chromium 158, `main` `b9f2910`, three runs each): **15 the same answer as
`main` — every page of the 13 that were lost — and 3 wrong on both** (a
timestamp compared across two callbacks, a frame that asks two more, a 5 ms
timer against a frame), none lost, none varying.

**The landing session's 41 newest pages** (`settle3`, `--dump-dom`, Chromium
158, `main` `5da8354`): `main` and this phase agree on **35 of 41**, and every
one of the six that differ is mended. Five are pages `main` cuts at its own
100,000 callbacks — `poll-the-clock-with-zero-timeouts` for 240, 300 and 600 ms,
and the message-channel and `postMessage` polls for 1,000 ms — which finish here
as they do in the browser; the sixth is
`poll-with-a-message-channel-for-300ms-then-a-5ms-timer`, `polled late` here
(the browser's answer) and `polled` on `main`, whose 5 ms timer is beyond the
16 ms budget once the poll has spent it. **None is lost**, and no answer varies
across four runs. The 11 that the pair of 20,000 turns and 250 ms lost are all
`done` or `done N` again. The five endless pages still stop early: 0.48 s (zero timeouts),
2.6–3.0 s (a message channel), 3.1–3.5 s (`postMessage`), 0.01 s (frames,
interval of 0) — `main` stops the first three at 0.11–0.64 s silently.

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
**400,000 callbacks in 0.48 s** — the same answer in every run — and says so. A
message channel that never yields stops at the same count in 2.6–3.0 s, a
`postMessage` chain in 3.1–3.5 s, where `main` cuts all three at its own
100,000 callbacks in 0.11–0.64 s and says nothing. A page whose animation frame
burns 1 ms was already fine on `main` (the frame re-arms 15 ms into the
future); the one that was not is a frame that outlives its interval.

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
four runs). `2048` is named under the table as painted at its first
frame, as it always was on `main`, its frame being one inside the budget;
`hextris` needs no line now, going idle after the frame it was given.

**The engine times re-taken on this machine, this head.** `hextris` 261–342 ms
over four runs, one frame, PNG md5 `77a32c8c…` every run, and no line on
standard error: with a frame counted as the callbacks asked for it, the page goes
idle after its first frame and nothing is left pending. At the head before it the
same four runs gave **430–446 ms, two or three frames and two different
pictures** — the frame budget was held between turns but not inside one, and a
turn runs every timer that is due, so a page with two frame callbacks due at the
same moment got both. The ratios above were taken with Chromium 158
before this mend, on a machine with a Chromium on it; they are the engine times
of that table against that Chromium's, and cannot be re-taken here (no
Chromium).

The honest limit of that 0.29× is unchanged from finding 1030: our Hextris
frame is the title screen *before* its intro has finished (the wordmark is
fainter; "Play!" is not drawn), Chromium's is taken after the load event, and
Chromium's number is mostly its own start-up (warm median 160.2 ms).

## What is still open

A page that animates is timed to its first frame and no further: there is no
steady-state measurement (frames per second, the cost of one more frame) and no
flag for a number of frames. The count of 400,000 is a guess at where an
endless page should stop, and on a machine twice as slow a page that needs a
second of real time would still be under it (it runs fewer callbacks, not
more) — but a page that genuinely needs more than 400,000 callbacks and never
yields is cut, and nothing in the engine can tell that page from one that never
ends. The cost of the higher count is the endless pages: 0.5–3.5 s instead of
`main`'s 0.1–0.6 s. A picture's `load` before the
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
finished, a poll of the clock in zero-delay timeouts finished, a queue of
25,000 pieces of work finished under `main`'s own count, an endless chain
stopped at the count it was given, well before the wall limit, a 100 ms timer
not run, and `a5 b1`, `b0 a10`, `c a b`.
