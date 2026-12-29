# `justify-content: start` and `normal` share one value, so `start` stretches auto tracks

**Found in Phase 1661** ([phase](../phases/1661-grid-auto-flow-and-auto-tracks.md)). The engine has
one `JustifyContent` value, `FlexStart`, for both `normal` and `start`, so an `auto` grid track is
stretched under `justify-content: start` as it is under `normal`. Chromium 158 keeps the track at its
content width under `start` (CSS Align 3 §10: `normal` stretches, `start` does not).

Measured on `main` `956680fe4` (probe `.scratch-next/fg/page4.html` of the phase, not committed): a
grid of `auto auto` with items of 30 and 90 px and `justify-content: start` puts the second item at
`x = 30` in Chromium, and at `x = 120` on the engine.

**Still open:** a `JustifyContent` value for `normal` apart from `start`, the grid's stretch gated on
it, and the flex containers left as they are.

## Files

`src/css/StyleResolver.cpp`, `include/litebird/css/StyleResolver.hpp`, `src/layout/LayoutBox.cpp`.

## Described in

CSS Align 3 §10 (`normal`, `start`), CSS Grid Layout 2 §12.6, `docs/phases/1661-grid-auto-flow-and-auto-tracks.md`.

## Note

Phase and finding are this task's pull request's number.
