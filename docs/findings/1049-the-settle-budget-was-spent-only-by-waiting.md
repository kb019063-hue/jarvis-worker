# A page's settle is spent by waiting, never by working

## What was wrong

`litebird --render-png page.html` — how every real page in
`tools/real_pages/` is opened — lets a page settle before it paints: the load
event, then `EventLoop::run_until_idle(16 ms)`. Three defects lived in that,
the last two found by the landing session after the one before.

**A page that never goes quiet could not be painted.** The budget was charged
only for the loop time it *skipped* to reach the next timer. A frame callback
that draws for 38 ms and re-arms `requestAnimationFrame` for 16 ms leaves the
next frame already due, because real time has passed it; the loop skipped
nothing, spent no budget, and ran to the 10 s wall limit. Hextris:
**10,303.3 ms**, the limit printed as a page load (finding 1030).

**Charging the budget against real time cut finite work.** The first mend to
`main` did that, and the landing session's 22 pages showed it: 8 lost — chains
of zero-delay timeouts painted at `0 1 2` where the browser and `main` had
`0 … 29 done`, `MessageChannel` slices, `postMessage` to self, a slow frame
whose `done` never ran — and on 4 of the 8 the answer changed between runs,
because 16 ms of real time is not a fixed amount of work.

**A counted settle cut finite work too.** The second mend stopped a page after
1,024 turns of work that was due at once, which is the same place on every
machine but not a place a browser stops at. A chain of 1,500 `MessageChannel`
turns, or 1,500 `postMessage`s to itself, was cut and the page painted with
nothing of it; a page that waits 30 ms by asking the clock in a loop of
zero-delay timeouts ran its 1,024 turns in about a millisecond and painted
before it had waited anything at all. And with the timers moved onto a clock
that stood still while a script ran, a 5 ms timer set before 30 ms of slow
script was behind a 1 ms timer set after it: `b1 a5` where the browser has
`a5 b1`.

## What changed

**The budget is skipped time.** It is charged for the loop time the settle
spent *waiting* — `skip_time` — and never for time a callback spent running, so
a 38 ms frame cannot eat the 16 ms a page gets to settle, and a page settles to
the same place on a slow machine and a fast one. On that, both earlier mends
agree, and it stays.

**A timer's due time is real.** `set_timeout` and `set_interval` schedule on
`steady_clock::now()` plus however far the loop has skipped (`clock_skew()`).
Waiting, and only waiting, moves a timer's due time; running a callback does
not, but real time passing does. So `setTimeout(a5, 5); burn(30);
setTimeout(b1, 1)` is `a5 b1`, as in a browser and on `main`.

**A zero-delay timeout is the immediate queue.** A timeout whose delay is 0 is
ahead of a delayed timer that has come due while a script ran, which is the
order a browser gives — a zero-delay timer is a task it may run at once and a
delayed one is not. `setTimeout(a10, 10); burn(30); setTimeout(b0, 0)` is
`b0 a10`; `setTimeout(a, 4); burn(20); setTimeout(b, 4); setTimeout(c, 0)` is
`c a b`, the two 4 ms timers still in due-time order. The zero-delay ones keep
the order they were set in.

**A frame is a timer of its own kind, counted.** `requestAnimationFrame`
schedules through `set_animation_frame`, and `turn()` counts those callbacks
apart. The paint path gives a page one animation frame; after that a frame
callback is not pending work, so an endless animation stops keeping the loop
alive. This is a count, so it is the same place on every machine.

**What never yields is stopped by a count that is far above any page that
ends.** A page that only ever re-arms itself at zero delay still runs, and
nothing can tell it from a page that waits 30 ms by asking the clock — the
first is endless, the second is finite, and turn for turn they are the same
page. So the paint path gives a page **40,000 turns** of always-due work, and
an endless page stops there. Counted, so the place is the same on every
machine and the page's picture is too. The count is set by what finite pages
need: the longest chain either landing set has is 1,500 turns, a poll of 30 ms
in zero timeouts is about 2,000 turns, three thousand timeouts set at once is
3,000, and 40,000 is an order of magnitude above all of them — so a page that
ends cannot reach it, whatever the machine does, while an endless page reaches
it in a second and a half.

Three lines on standard error say which limit ended a settle (wall, frames,
turns), and `tools/bench/bench_pages.py` reads them apart.

## What it is worth

**The landing session's 28 new pages** (`settle2`, `--dump-dom`, six runs each
with this tree): **25 the same answer as Chromium 158, 3 wrong on both this and
`main`** (a 16 ms timer against the 17 ms one behind it, an interval of 4 ms
five times over, a frame that asks a frame from inside a zero timeout), **none
lost, and every run of every page the same answer**. On the head before this
one, 5 of the 28 were lost: the two 1,500-turn chains, the two clock polls, and
the 5 ms/1 ms order.

**The 22 pages of the round before**, unchanged: 18 the same as the browser,
1 mended (`slow-timeout-then-a-1ms-timeout` says `slow done` where `main` says
`slow`), 3 wrong on `main` too (a picture's `load`, a 100 ms timer beyond the
budget, a second animation frame), and no page whose answer varies between
runs. As pictures, three runs each: `main` 18 of 22, this 19 of 22.

**The endless page**: a page that logs and re-arms a zero-delay timeout forever
is cut at **40,001 turns in 1.5 s**, the same answer in every run (1.4 MB of
log to build, dump and paint), where `main` stops at the 10 s wall limit —
5.6–6.0 s on this machine, 10.15 s on the slower one that measured finding
1030.

## What it does not fix

A picture's `load` before the budget, a 100 ms timer, and a second animation
frame are still not waited for — on `main` as here. Steady-state animation is
not measured, and there is no flag that asks for a number of frames. The turn
limit is a guess at where an endless page should stop — a finite page that
needed more than 40,000 turns of always-due work before it ended would be cut
by it, and nothing in the engine can tell that page from one that never ends.

## Reproduce

```
make -j2 all
python3 tools/real_pages/capture.py build/real-pages
./build/litebird --render-png /tmp/hex.png --map-origin=http://bench.test=build/real-pages \
    --url=http://bench.test/hex/index.html build/real-pages/hex/index.html
```

prints "the page was painted after 1 animation frame(s)" and writes one PNG
(md5 `77a32c8c…`) in about 300 ms; `main` stops the same page at the 10 s wall
limit. The suite
`tests/suites/1049-a-page-that-animates-is-painted-at-its-first-frame.cpp`
holds the limits and the timer order without an engine: one frame per run,
zero-delay work behind that frame kept, a chain of 1,500 turns finished, a poll
of the clock in zero timeouts finished, an endless chain cut at exactly the
turn it was given, well before the wall limit, a 100 ms timer not run, `a5 b1`,
`b0 a10` and `c a b`.
