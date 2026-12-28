# Phase 1476: every waiting animation callback runs in one frame

[Finding 1476](../findings/1476-callbacks-asked-apart-were-frames-apart.md).
What is left is [its task](../tasks/1476-every-waiting-animation-callback-runs-in-one-frame.md).

## What was wrong

Every `requestAnimationFrame` callback carried a due time of its own: the
moment it was asked for, plus 16 ms. Two callbacks asked for a few
milliseconds apart — a navigation handler that registers a few, say, with
some work between them — therefore came due in different turns and were
counted as two different frames. Phase 1049 had already made the callbacks
that come due in one turn one frame; callbacks asked for apart fell outside
that, and fell in the worst way: a host that paints a page after a counted
number of frames (the settle's frame budget) spent its one frame on the
first callback and dropped the rest, marked consumed though they never ran.

The stamps differed too: each callback was handed the clock at the moment
it ran, so a slow callback early in a frame pushed later callbacks' times
later, where a browser hands a whole frame one time.

## What changed

- **`EventLoop::begin_animation_frame(now, taken)`** takes every waiting
  frame callback registered before the moment as the one frame that is due,
  counts the frame once, and marks those callbacks consumed. A callback
  asked for during the frame is not in it — it belongs to the next. When
  the settle's frame budget is spent it takes nothing and returns false:
  the callbacks keep waiting for a frame a later settle may give them,
  instead of being dropped.
- **`EventLoop::animation_frame_time()`** is that frame's one time, held
  while its callbacks run. A frame callback asked for meanwhile waits from
  the running frame's time.
- **`requestAnimationFrame`** (`src/js/JsInterpreter.cpp`) hands its
  callback the frame's time.

A turn now collects timeouts and intervals as before and takes its frame
through `begin_animation_frame`, merged into the same due order; the
per-turn frame counting is gone, the budget living in the take. Outside a
settle there is no budget and every due frame is taken, as before.

## Measured

The new suite, `tests/suites/1476-every-waiting-animation-callback-runs-in-one-frame.cpp`:
callbacks asked four milliseconds apart both run under a one-frame budget,
counted as one frame (the count `animation_frames_run()` moves by) and
handed the same time; a callback asked for during a frame is still waiting
when that frame's budget is spent and runs in the next; and a callback
behind one that burns thirty milliseconds still gets the frame's time.
With the fix set aside the suite fails at its first block — the second
callback is dropped — so the behaviour it pins is the new one's.

`make test` passes every suite (1,268 with this one added), suite 1049's
painted-at-its-first-frame cases among them; `make js-conformance`,
`make dom-conformance` and `make wpt` are unchanged.
