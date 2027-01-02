# Finding 1774 — one interrupted ancestor cancelled the whole scrollIntoView

## What was wrong

A smooth `scrollIntoView` request owned all of its ancestor moves in one
request object. Cancelling that object for one scrolling box therefore stopped
moves on every other box, and the single Promise could not represent the
individual interruption and completion results. Offset setters also had no
connection to the pending smooth request, and the operation had no
`scrollend` delivery.

## What changed

[Phase 1774](../phases/1774-scroll-into-view-interruption.md) replaces that
request-wide ownership with per-scrollport operations and a small aggregate
result state. A new scroll or direct offset write cancels only the matching
port's operation. Other ancestor operations continue, and the aggregate
Promise resolves interrupted when any ancestor was interrupted. Normal element
smooth completion is queued after `scroll` and before `scrollend`; element
instant completion keeps Chromium's earlier Promise-reaction ordering. Viewport events use the
document's bubbling path, preserving `document` as the target at `window`.

The implementation retains the existing single queued smooth jump. It does
not introduce a separate animation clock or attempt to repair transformed
geometry and the other geometry boundaries in the same change.

## Verification

The new independent fixture and `TEST(scroll_into_view_interrupts_and_ends)`
cover eleven Chromium-matched cases, including nested inner and outer
interruption, nearest-container supersession, same-position writes, Promise
results, and event order. A second suite covers the viewport event path. The
focused suites, the existing 1373 suite, and all ten scroll-related suites pass.
GC-stress runs preserve the fixture answers.
The full plain test run stops at the pre-existing suite-906 timing assertion;
the base-engine control fails there too, and the isolated suite passes.

## Still open

Interpolated frames, a shared animation clock, broader scrolling-API Promise
behavior, general same-task event coalescing, coordinated visual-viewport
behavior, viewport-specific Promise/event timing, and the geometry boundaries
listed in the follow-up task remain open. See
[the task](../tasks/1373-scroll-into-view-boundaries.md) and
[Phase 1774](../phases/1774-scroll-into-view-interruption.md).
