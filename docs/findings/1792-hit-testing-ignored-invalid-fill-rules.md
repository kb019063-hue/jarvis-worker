# Finding 1792: Hit testing ignored invalid fill rules

On the Phase 1762 trial, every invalid rule in `isPointInPath(path, x, y,
rule)` was treated as `nonzero`, including after the frame was discarded.
Chromium 158 instead converts the rule and throws `TypeError`. On an
independent 145-reading trial, the current-path overload likewise ignored
invalid or object-valued rules and skipped observable numeric conversions.
Main differed from Chromium on 104 readings. Phase 1792 mends those 104 and
loses none: the coordinate and enum conversions happen in order, even when
the hit test itself cannot succeed. It leaves the error realm and other
canvas operations open.

Reproduce with `tests/canvas/1792-hit-test-fill-rule.{html,js}` and
`tools/watch/try.sh`; details and controls are in
[Phase 1792](../phases/1792-ispointinpath-validates-its-fill-rule.md).
