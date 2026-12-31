# Finding 1587: the stamp is the frame's grid point, not its start

## The mechanism

A browser's compositor hands every frame's callbacks a time on the frame
grid — the vsync the frame is aligned to — which can be later than a
`performance.now()` the page read on its way into the frame. Litebird had
no compositor: a frame is a 16 ms timer, and the callback was handed the
timer's wake-up instant, the frame's raw start, off the grid and never
later than the clock. The two are tellable apart by a page that compares
the stamp with a clock read taken just before the frame.

The fix is one `std::ceil` on a value the callback already computed: the
stamp is the frame's elapsed time rounded **up** to the next grid point of
the frame interval. Up, not down, is the whole of the semantics:

- the stamp is the first grid point at or after the frame's start, so it
  is no earlier than the frame's own start and no earlier than any clock
  read taken on the way in (a read before the frame's start is below the
  stamp by construction);
- every callback of one frame keeps the frame's one stamp — the rounding
  is applied to the frame's shared time, not per callback, so Phase 1476's
  single-stamp behaviour is untouched;
- successive frames' stamps are strictly increasing: the frames are an
  interval apart, so their grid points are too;
- the frame interval and the grid are one named constant
  (`kFrameIntervalMs`), so the timer that creates the frames and the grid
  their stamps are aligned to cannot drift apart.

## What a suite can and cannot see

The suite (`1587-the-frames-stamp-is-rounded-to-the-frame-grid`) kills
both mutations of the new line: no rounding (the grid check — the frame's
start is essentially never on the grid) and rounding down (the stamp
lands at or before the frame's start, below a read taken 14 ms into the
frame's 16 ms wait). The down-mutation kill is probabilistic in
principle — the registration must land in a narrow band of the grid for
the floored stamp to stay above the read — and the suite's six chained
rounds make the chance of a miss negligible. That construction is recorded
in the suite's header and the phase doc rather than dressed up as a
deterministic proof; the no-rounding kill is deterministic.

What the suite cannot see is the *value* of the grid: 16 ms is this
engine's frame interval, and a browser's is its vsync cadence (~16.67 ms
at 60 Hz). The finding is about the *shape* — a frame's callbacks get one
time, on the frame's grid, at or after the frame's start — and the grid
is whatever the engine's frame interval is, kept in one place.

## Files

`src/js/JsInterpreter.cpp` (`requestAnimationFrame`'s install),
`tests/suites/1587-the-frames-stamp-is-rounded-to-the-frame-grid.cpp`
