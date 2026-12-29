# Finding 1500 — `clip-path` and `clip` were dropped, so the box was painted whole

**Status: fixed** for `clip-path: inset()` and `clip: rect()`. Still open: the
rest of row 135 (`clip-path: circle()` and other shapes, `filter: opacity(0)`,
`mask-image`, a paused animation, `scale: 0` on a percentage `translate`, and
the rasterising of a rotated rectangle).

**Severity:** a box with `clip-path: inset(50%)` or `clip: rect(0,0,0,0)` was
painted in full, 960 pixels of its 40x24 box where Chromium 158 paints none.

**Cause.** The parser's list of supported properties did not name `clip` or
`clip-path`, so their declarations never reached the cascade. Nothing painted a
clip for a box.

**Evidence.** Chromium 158.0.0 against `main` and the branch, one box per
page, pixel counts and bounding boxes (phase 1500, the table). Four of the six
probe pages match Chromium after the fix; `clip-path: circle(0)` does not, and
is still open.
