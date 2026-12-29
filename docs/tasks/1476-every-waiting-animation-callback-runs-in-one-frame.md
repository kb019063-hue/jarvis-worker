# Every waiting animation callback runs in one frame

**Every waiting animation callback runs in one frame** since Phase 1476
([phase](../phases/1476-every-waiting-animation-callback-runs-in-one-frame.md),
[finding](../findings/1476-callbacks-asked-apart-were-frames-apart.md)):
`begin_animation_frame` takes every callback asked for before the frame as
that frame, counts it once and stamps it once; a callback asked for during
the frame belongs to the next, and one past a settle's frame budget keeps
waiting. The suite is
`tests/suites/1476-every-waiting-animation-callback-runs-in-one-frame.cpp`.

**Phase 1587 (PR #1587, finding 1587) took the first open item — the frame's stamp, rounded:** the callback's stamp is now the frame's elapsed time rounded **up** to the next grid point of the frame interval (`kFrameIntervalMs = 16`, one named constant shared with the frame timer, so the grid and the timer cannot drift apart), as a browser's compositor hands every frame's callbacks a vsync-aligned time, which can be later than a `performance.now()` the page read on its way into the frame. Rounding up, never down, is the whole of the semantics: the stamp is the first grid point at or after the frame's start — no earlier than the frame's own start and no earlier than any clock read taken on the way in — while every callback of one frame keeps the frame's one stamp (this row's cutoff and single-stamp behaviour untouched) and successive frames' stamps are strictly increasing. A callback that never saw a frame keeps the raw elapsed time. Suite `tests/suites/1587-the-frames-stamp-is-rounded-to-the-frame-grid.cpp`: six chained frames, each round's read taken 14 ms into the frame's 16 ms wait (always before the frame's start), checking the stamp is on the grid, not before the read, not far past it, and strictly after the previous frame's; it kills both mutations of the new line — no rounding (the grid check, deterministic) and rounding down (the "not before the read" check; the kill is probabilistic in principle, the registration must land in a narrow band of the grid, and six rounds make the chance of a miss negligible — recorded in the suite's header). `make -j2 test` 1350/1350; whole test262 (`built-ins language annexB`, 47,967 tests) identical — 41,515 pass both binaries, 0 diff either way.

**Still open**, each a piece of work that can land alone:

- **A frame across documents.** A parent's callbacks and an iframe's run
  in an order a browser interleaves by document; Litebird runs them in
  registration order on the one loop.
