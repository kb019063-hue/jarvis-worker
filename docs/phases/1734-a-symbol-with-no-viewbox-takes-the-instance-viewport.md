# Phase 1734 — A `<symbol>` with no `viewBox` takes the instance's viewport

- **Finding:** [1734 — The no-viewBox symbol was unwritten, not broken](../findings/1734-the-no-viewbox-symbol-was-unwritten.md)
- **Task:** [A `<use>` instance's viewport is the percentage basis inside it](../tasks/1703-a-use-instances-viewport-is-the-percentage-basis-inside-it.md)
- **Suite:** `tests/suites/1734-a-symbol-with-no-viewbox-takes-the-instance-viewport.cpp`
- **Pull request:** `#1734`
- **Date:** 2026-12-31

## What was open

Phase 1703 threaded the painter's own `ref_w`/`ref_h`/`ref_size` into
`resolve_element_style` and `resolve_paints`, so a stylesheet's percentage
stroke length inside a `<use>` instance resolves against the instance's
viewport instead of the DOM walk's nearest `<svg>` ancestor. Its suite proved
the rule for a `<symbol viewBox="0 0 20 20">` (a 20×20 user space) and for a
resized `<svg>` instance (a 40×40 user space).

Its task file left one arrangement unwritten:

> A `<use>` instance whose viewport is a **`<symbol>` with no `viewBox`**,
> which takes the instance's `width`/`height` as its user space — the painter
> treats it the same way and the suite's symbol case has a viewBox, so this is
> unwritten rather than unknown.

Reading the painter does show the same rule already applied: in
`src/render/SvgRenderer.cpp`'s `"use"` branch, `sym_ref_w`/`sym_ref_h` start
from the instance's `uw`/`uh` (the `<use>`'s `width`/`height`, resolved in the
enclosing viewport, defaulting to `ref_w`/`ref_h`), and a symbol's `viewBox`
replaces them only when one is present and valid. No engine change was needed;
the work is to hold that arrangement to measured pixels, and to check the
percentages on the `<use>`'s own `width`/`height` that determine it.

## What changed

No engine source change. `tests/suites/1734-a-symbol-with-no-viewbox-takes-the-instance-viewport.cpp`
adds five measured cases on a 120×80 root viewport (diagonal 101.823, so a
root-based `stroke-width: 50%` is 50.91 units):

1. A no-viewBox `<symbol>` instanced 20×20 at (10, 10): its user space is
   20×20, diagonal 20, so `50%` is 10 units and the stroke band around
   `rect x=10..14` is device [15, 29]. Device x=22 is ink; x=12, x=32 and x=40
   are blank, where the root's basis would paint ink.
2. The same document with `stroke-width="50%"` as an **attribute** on the rect,
   compared pixel for pixel across the entire y=22 scanline. The attribute
   path takes `ref_size` directly and is the control that must not move.
3. A 40×40 instance of the same no-viewBox symbol: diagonal 40, `50%` is 20
   units, band device [10, 34]; device x=32 is ink, and x=8 and x=46 are blank
   where the root's basis would paint.
4. An inherited `50%` on a `<g>` inside a no-viewBox symbol, resolved against
   the instance's viewport too.
5. `width="25%" height="25%"` on the `<use>` itself, resolved in the
   enclosing 120×80 viewport to a 30×20 instance (diagonal 25.495, `50%` =
   12.747 units, band device [13.63, 30.37]), compared against the attribute
   path pixel for pixel and separated from the root's basis at device x=36.

The suite fails if `sym_ref_w`/`sym_ref_h` ever fall back to the root's
dimensions when a symbol has no `viewBox`, or if percentage `<use>` dimensions
stop resolving against the enclosing viewport.

## Measured

`make suite SUITE=tests/suites/1734-a-symbol-with-no-viewbox-takes-the-instance-viewport.cpp`
passes 1/1 on the head with no engine change. Phase 1703's suite passes too,
and `make test` passes the new suite; as in Phase 1689, that full run tripped
the timing-sensitive `worker_concurrent_startup_nested_and_clean_shutdown`
suite in this sandbox (`wait_for(js, "done === 8")`), which passes alone under
`make suite SUITE=worker_concurrent_startup_nested_and_clean_shutdown`. The
sandbox also lacks the memory to compile `build-asan/test_suite.o` for
`make asan-suite`, so the sanitizer suite is left to CI; no engine source
changed. `make reftests` shows only the pre-existing failures and its ledger
is unchanged.

`getComputedStyle` still answers a percentage as written (as CSSOM and SVG 2
both say it should), so as Phase 1703 recorded, nothing here is visible to
script and no script-facing reader needed a change.
