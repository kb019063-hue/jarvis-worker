# Every waiting animation callback runs in one frame

**Every waiting animation callback runs in one frame** since Phase 1476
([phase](../phases/1476-every-waiting-animation-callback-runs-in-one-frame.md),
[finding](../findings/1476-callbacks-asked-apart-were-frames-apart.md)):
`begin_animation_frame` takes every callback asked for before the frame as
that frame, counts it once and stamps it once; a callback asked for during
the frame belongs to the next, and one past a settle's frame budget keeps
waiting. The suite is
`tests/suites/1476-every-waiting-animation-callback-runs-in-one-frame.cpp`.

**Still open**, each a piece of work that can land alone:

- **The frame's stamp, rounded.** Chromium hands a frame's callbacks a
  time on the frame grid, which can be later than a `performance.now()`
  the page read on its way in; Litebird hands them the frame's start, never
  later than the clock. A page that compares the two can tell them apart.
- **A frame across documents.** A parent's callbacks and an iframe's run
  in an order a browser interleaves by document; Litebird runs them in
  registration order on the one loop.
