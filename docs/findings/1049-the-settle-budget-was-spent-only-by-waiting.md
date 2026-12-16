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

**What never yields costs a count, and every count below `main`'s cut a page
that ends.** A page that only ever re-arms itself at zero delay still runs, and
nothing can tell it from a page that waits 300 ms by asking the clock: the first
is endless, the second is finite, and turn for turn they are the same page. Four
attempts at where to stop it:

- a **count** of 1,024 turns cut a 1,500-turn chain; 40,000 turns was reached
  inside 20 ms on the CI runner and cut a suite's poll of the clock;
- **real time** of 250 ms cut `verify-worker-terminal-error-safety`'s page,
  which waits on twelve 25 ms fetches in zero-delay timeouts;
- **both together** — 20,000 turns *and* 250 ms — spared those and then lost
  **11 of Lander's 41 pages**, every one a page that ends in the browser and on
  `main` in 0.28–2.15 s: clock polls for 300 and 600 ms by message channel, by
  `postMessage` and by promise with a zero timeout; a message channel 60,000 and
  99,000 turns deep; a `postMessage` 41,000 deep; three queues of 25,000 or
  60,000 pieces of work. Beside a build, 16 were lost. A second condition does
  not repair a count that is below `main`'s: the pages it cuts are pages `main`
  finishes.

So there is **one count and no second limit**, and it is above `main`'s:
**400,000 callbacks**, four times what `main` gives a page before it stops the
loop silently. A poll of the clock for a second runs about 100,000 callbacks
here, up to twice that on a slower machine; a page that never yields is stopped
at 400,000 in 0.5–3.5 s. `main`'s own cut is still there, and the difference is
that ours says so: "the page's callbacks were cut off after 400,000 callbacks
with more still due (the count a page is given)" — the count, because the count
is what ended the loop (the line before this one said "20000 turns and 250 ms"
even when the callbacks' cap was what stopped the page).

Three lines on standard error say which limit ended a settle (wall, frames,
callbacks), and `tools/bench/bench_pages.py` reads them apart.

## What it is worth

**The landing session's `settle4`, 18 pages about the frame alone**: 15 the same
answer as `main` — all 13 that a frame budget counting callbacks had lost — and
3 wrong on both, none differing between runs. A frame is every callback asked
for before it, not one callback; what a callback asks for during the frame is
the next frame, and the budget of one leaves it out.

**The landing session's 41 newest pages** (`settle3`, `--dump-dom`, Chromium 158,
`main` `5da8354`): **35 of the 41 the same answer as `main`, the other six all
mended, none lost, no answer varying across four runs.** Five of the six are
pages `main` cuts at its own 100,000 callbacks: the clock polls by zero timeouts
for 240, 300 and 600 ms, and the message-channel and `postMessage` polls for
1,000 ms. The sixth is `poll-with-a-message-channel-for-300ms-then-a-5ms-timer`:
`polled late` here, which is the browser's answer, and `polled` on `main`, whose
5 ms timer is beyond the budget once the poll has spent it. All 11 pages the
turn-and-time pair lost are `done` or `done N` again. The rest of the pages that
are wrong on both stay wrong on both (see below).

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

**The endless pages**: a page that logs and re-arms a zero-delay timeout forever
is cut at **400,000 callbacks in 0.48 s** — the same answer in every run — where
`main` stops at the 10 s wall limit: 5.6–6.0 s on this machine, 10.15 s on the
slower one that measured finding 1030. A message channel that never yields stops
at the same count in 2.6–3.0 s and a `postMessage` chain in 3.1–3.5 s, where
`main` cuts all three at its own 100,000 callbacks in 0.11–0.64 s and says
nothing.

## What it does not fix

A picture's `load` before the budget, a 100 ms timer, and a second animation
frame are still not waited for — on `main` as here. Steady-state animation is
not measured, and there is no flag that asks for a number of frames. The count
is a guess at where an endless page should stop: a page that genuinely needs
more than 400,000 callbacks and never yields is cut, and nothing in the engine
can tell it from one that never ends. What the higher count costs is the endless
pages, 0.5–3.5 s where `main` takes 0.1–0.6 s.

## Reproduce

```
make -j2 all
python3 tools/real_pages/capture.py build/real-pages
./build/litebird --render-png /tmp/hex.png --map-origin=http://bench.test=build/real-pages \
    --url=http://bench.test/hex/index.html build/real-pages/hex/index.html
```

prints "the page was painted after 1 animation frame(s)" and writes one PNG
(md5 `77a32c8c…`, four runs, one frame) in about 360 ms; `main` stops the same
page at the 10 s wall limit. The suite
`tests/suites/1049-a-page-that-animates-is-painted-at-its-first-frame.cpp`
holds the limits and the timer order without an engine: one frame per run,
zero-delay work behind that frame kept, a chain of 1,500 turns finished, a poll
of the clock in zero timeouts finished, a queue of 25,000 pieces of work
finished under `main`'s own count, an endless chain stopped at the count it was
given, well before the wall limit, a 100 ms timer not run, `a5 b1`, `b0 a10` and
`c a b`.
