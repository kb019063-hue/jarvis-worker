# `roundRect` preserves elliptical corner radii since Phase 454

**`roundRect` preserves elliptical corner radii since Phase 454** ([`docs/phases/454-roundrect-elliptical-radii.md`](docs/phases/454-roundrect-elliptical-radii.md), [finding 454](docs/findings/454-the-pair-became-no-radius.md)): after Phase 443 kept four circular radii, both direct and `Path2D` routes still converted `{x:20,y:5}` (and the engine's inner-array spelling `[20,5]`) to one number, got `NaN`, clamped it to zero and drew a square corner. Comparing direct with `Path2D` could not find it because both were identically wrong; the independent oracle is a hand-built path using the already-correct `ellipse()`. The shared `round_rect` geometry now takes four `Point`s (`x` horizontal, `y` vertical), scalar overloads end there with equal axes, `Path2D::Op` records all eight values, and the four corners are four lines plus four calls to `ellipse` — no second curve approximation. Overlap uses one common minimum factor, horizontal sums against width and vertical sums against height, preserving each ellipse's aspect ratio. Both bindings accept DOMPointInit objects and the existing nested-array points, and spread the complete pair through 1/2/3/4-value sequences. A zero axis makes the whole corner square, avoiding a diagonal where a degenerate ellipse was skipped.

**Bite proof:** point→zero and y→x fail Part 1's manual ellipse; vertical overlap using x fails Part 5's tall case; dropping y only at replay fails Phase 443's relational assertion.

**Closed by later phases:** Phase 466 rejects negative components and sequences outside 1..4 with `RangeError`; Phase 475 swaps corner identities when dimensions flip.

**Still open:** no other limitation from this radius-geometry task is known.

## Files

`include/litebird/render/Canvas2D.hpp`, `include/litebird/render/Path2D.hpp`, `src/render/Canvas2D.cpp`, `src/js/DomHtmlBindings.cpp`, `tests/suites/454-roundrect-elliptical-radii.cpp`

## Described in

[`docs/phases/454-roundrect-elliptical-radii.md`](docs/phases/454-roundrect-elliptical-radii.md), [`docs/findings/454-the-pair-became-no-radius.md`](docs/findings/454-the-pair-became-no-radius.md); HTML §4.12.5.1

## Note

A relational oracle is no longer independent when both sides join above the defect. Direct and recorded `roundRect` both drew the same square; the manual `ellipse()` path joins below the lost x/y representation. Test both orientations: the wrong overlap calculation passed 15×5 and failed only 5×15.
