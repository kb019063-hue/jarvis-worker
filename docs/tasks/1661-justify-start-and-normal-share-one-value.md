# `justify-content: start` and `normal` share one value, so `start` stretches auto tracks

**Found in Phase 1661** ([phase](../phases/1661-grid-auto-flow-and-auto-tracks.md)). The engine has
one `JustifyContent` value, `FlexStart`, for both `normal` and `start`, so an `auto` grid track is
stretched under `justify-content: start` as it is under `normal`. Chromium 158 keeps the track at its
content width under `start` (CSS Align 3 §10: `normal` stretches, `start` does not).

Measured on `main` `956680fe4` (probe `.scratch-next/fg/page4.html` of the phase, not committed): a
grid of `auto auto` with items of 30 and 90 px and `justify-content: start` puts the second item at
`x = 30` in Chromium, and at `x = 120` on the engine.

**Done in Phase 1719**
([phase](../phases/1719-justify-content-normal-stretches-auto-tracks.md),
[finding](../findings/1719-justify-content-start-stretched-like-normal.md)):
`JustifyContent::Normal` is its own value (and the initial value), the
grid's auto-track stretch is gated on it alone, and flex reads `normal`
as `flex-start` exactly as before. The suite is
`tests/suites/1719-justify-content-normal-stretches-auto-tracks.cpp`.

## Files

`src/css/StyleResolver.cpp`, `include/litebird/css/StyleResolver.hpp`, `src/layout/LayoutBox.cpp`.

## Described in

CSS Align 3 §10 (`normal`, `start`), CSS Grid Layout 2 §12.6, `docs/phases/1661-grid-auto-flow-and-auto-tracks.md`.

## Note

Phase and finding are this task's pull request's number.
