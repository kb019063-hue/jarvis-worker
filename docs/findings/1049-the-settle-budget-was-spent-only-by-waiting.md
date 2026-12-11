# The settle was timed, not counted

## What was wrong

`litebird --render-png page.html` — how every real page in
`tools/real_pages/` is opened — lets a page settle before it paints: the load
event, then `EventLoop::run_until_idle(16 ms)`. Two defects lived in that.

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

## What changed

The settle is counted, and the clock its timers are compared on is not the
real one.

- `EventLoop::schedule_now()` is the clock timers are scheduled and compared
  on. In a one-shot host that skips time it is the loop's own clock, moved
  only by `skip_time`; `now()` (what `performance.now()` and `Date` read)
  stays real, so a callback that burns 40 ms still burns 40 ms — it just does
  not drag the timer timeline 40 ms forward.
- `requestAnimationFrame` schedules through `set_animation_frame`, and `turn()`
  counts those callbacks apart. A host can give a page `max_frames` frames;
  after that a frame callback is not pending work, so an endless animation
  stops keeping the loop alive, while work that is due at once still runs.
- `max_rounds_at_once` bounds turns of work that is due at once (1,024 in the
  paint path): a page whose only work is to re-arm itself at zero delay stops
  at the same turn on every machine instead of at the wall limit.
- Three different lines on standard error say which limit ended a settle (wall,
  frames, turns). `tools/bench/bench_pages.py` reads the wall stop and the
  counted stops apart.

## What it is worth

- 22 pages, `--dump-dom`, six runs, Chromium 158: `main` agrees on 18, this on
  19, and the three left (a picture's `load`, a 100 ms timer beyond the budget,
  a second frame) are wrong on `main` too. One page `main` had wrong is mended:
  `slow-timeout-then-a-1ms-timeout` now says `slow done`, as the browser does,
  because a 1 ms timer after a 40 ms callback is 1 ms away in loop time.
- The same pages as pictures (three runs): `main` 18 of 22, this 19 of 22.
- An endless zero-delay chain: `main` 10.15 s and three different answers in
  three runs; this 1.06 s at 1,024 turns, one answer in six runs.
- The six benchmark pages are all timed, Hextris at **295.3 ms** (**0.29×**
  Chromium cold), one frame, one picture.

## What it does not fix

A picture's `load` before the budget, a 100 ms timer, and a second animation
frame are still not waited for — on `main` as here. Steady-state animation is
not measured, and there is no flag that asks for a number of frames.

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
holds the counted limits without an engine.
