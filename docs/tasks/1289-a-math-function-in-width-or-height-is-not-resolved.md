# A math function in `width` or `height` is not resolved to a length, and a negative one is not clamped to zero

Found by Phase 1289 ([phase](../phases/1289-abs-and-sign-fold-in-a-calculation.md),
[finding](../findings/1289-abs-and-sign-were-echoed-as-written.md)). The same
resolver that answers `margin-left: min(1px, 2em)` with `1px` now does not reach
`width`, and a negative width is not clamped where the browser clamps it:

| declaration | this engine | Chromium 158.0.0 |
| --- | --- | --- |
| `width: calc(abs(4em))` | declared `abs(4em)`, computed `0px` | `64px` |
| `width: abs(-4em)` | declared `abs(-4em)`, computed `784px` | `64px` |
| `width: calc(1px - 3px)` | declared `calc(-2px)`, computed `784px` | `0px` |
| `height: calc(abs(-4em))` | declared `abs(-4em)`, computed `0px` | `64px` |
| `width: min(1px, 2em)` | `1px` | `1px` (already agrees) |

The `784px` is the used width of an `auto` box, so a negative computed width is
being treated as `auto` where CSS 2.1 §10.4 clamps it to zero.

**Measure first**: how the used size is decided for `width`, `min-width`,
`max-width`, `height`, a replaced element and a flex or grid item; whether the
clamp to zero happens at computed or used time (getComputedStyle answers `0px`
in Chromium for a negative width, not `auto`); and what a percentage or `auto`
inside the calculation does to each.

## Files

`src/layout/LayoutTree.cpp`, `src/layout/LayoutBox.cpp` (the used size),
`src/js/DomStyleBindings.cpp` (what the computed value answers first)
