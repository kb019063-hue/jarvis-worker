# Phase 1587: the frame's stamp is rounded to the frame grid

## What was wrong

The task row "Every waiting animation callback runs in one frame" left,
first of two: *the frame's stamp, rounded* — *"Chromium hands a frame's
callbacks a time on the frame grid, which can be later than a
`performance.now()` the page read on its way in; Litebird hands them the
frame's start, never later than the clock. A page that compares the two can
tell them apart."*

`begin_animation_frame` stamped the frame with the exact `now` the loop
waked at, and `requestAnimationFrame`'s callback handed the page
`frame_time - time_origin` — the frame's raw start, off the grid.

## What changed

`src/js/JsInterpreter.cpp`: the frame interval is now one named constant
(`kFrameIntervalMs = 16`, the interval the frame timer itself is created
with, so the grid and the timer cannot drift apart), and the callback's
stamp is the frame's elapsed time **rounded up** to the next grid point of
that interval:

```cpp
const double stamp = (frame_time && elapsed > 0.0)
    ? std::ceil(elapsed / kFrameIntervalMs) * kFrameIntervalMs
    : elapsed;
```

Rounding up, never down, is the whole of the semantics: the stamp is the
first grid point at or after the frame's start, so it is no earlier than
the frame's own start and no earlier than any `performance.now()` the page
read on its way into the frame (the read is before the frame's start, the
stamp is at or after it), while every callback of one frame keeps the
frame's one stamp (Phase 1476, whose cutoff and single-stamp behaviour are
untouched) and successive frames' stamps are strictly increasing (the
frames are an interval apart, so their grid points are too). A callback
that never saw a frame keeps the raw elapsed time, as before.

## Measurement

This is a behaviour change, not a cost one: the rounding is one
`std::ceil` on a value the callback already computed, and the bench's
cases do not drive animation frames, so no speedup is claimed. The
verification is the suite.

## Verification

`tests/suites/1587-the-frames-stamp-is-rounded-to-the-frame-grid.cpp` —
six chained frames. Each round registers its callback, busy-waits to a
fixed point 14 ms into the frame's 16 ms wait (the frame cannot fire before
its timer's due time, so the read is always before the frame's start), and
the callback checks its stamp against that read: on the grid (a multiple
of 16), not before the read on the way in, not more than a couple of grid
cells past it (whatever the machine's latency), and strictly after the
previous frame's stamp. The next round's callback is asked for *during*
the running frame, so the chain also rides Phase 1476's cutoff.

The suite kills both mutations of the new line, each run against the real
code:

- **killed — no rounding** (the pre-change behaviour, raw frame start):
  the grid check fires — the frame's start is essentially never on the
  grid.
- **killed — rounding down** (`std::floor`): the stamp lands at or before
  the frame's start, below the read taken 14 ms into the frame's wait,
  unless the registration happens to land in a narrow band of the grid;
  the "not before the read" check fires. The check is probabilistic in
  principle (the band is ~1/16 of the grid per round) and six rounds make
  the chance of a miss negligible — recorded here rather than hidden, with
  the construction that makes it so.

- `make -j2 test`: 1350/1350 suites including the new one.
- Whole test262 (`built-ins language annexB`, 47,967 tests): **41,515 pass
  on both binaries, 0 diff either way** (rAF is not a test262 feature; the
  check covers the shared engine file the change touches).

## Still open

The row's second item — a frame across documents (a parent's callbacks and
an iframe's interleaved by document, as a browser interleaves them) —
remains open, as the row says.
