# Finding 1476: callbacks asked apart were frames apart

- **Phase:** [1476](../phases/1476-every-waiting-animation-callback-runs-in-one-frame.md)
- **Suite:** `tests/suites/1476-every-waiting-animation-callback-runs-in-one-frame.cpp`
- **Date:** 2026-12-27

## What a page saw

```js
requestAnimationFrame(a);
busy(4);   // a few milliseconds of work
requestAnimationFrame(b);
// a host that gives the page one frame to paint: only a runs, b is gone
```

## What was found on the way

1. **A frame callback's due time was its own**: registration time plus
   16 ms (`EventLoop::set_animation_frame`). Phase 1049 made the callbacks
   due in one turn one frame, but callbacks asked for apart came due apart,
   in different turns, and were counted as different frames.
2. **Over-budget callbacks were dropped, not deferred.** A turn marked
   every due one-shot consumed as it collected them; the frame-budget
   check then skipped running the ones past the budget — consumed, and
   never to run. A settle could end with a page painted mid-animation
   simply because its callbacks were registered a few milliseconds apart.
3. **The stamps were per-callback.** Each callback computed the elapsed
   time when it ran, so one frame's callbacks disagreed about what time
   the frame was, by however long the earlier ones took.

Fixed by Phase 1476: the frame is taken whole when it begins, counted
once, stamped once, and what the budget cannot take keeps waiting.
