# A `Path2D` preserves all four `roundRect` radii since Phase 443

**A `Path2D` preserves all four `roundRect` radii since Phase 443** ([`docs/phases/443-four-radii-through-a-path.md`](docs/phases/443-four-radii-through-a-path.md), [finding 443](docs/findings/443-the-sequence-became-nan.md)): Phase 426 recorded one radius, so `p.roundRect(5,5,40,40,[15,0,0,0])` converted the sequence itself with `ToNumber`; it became `NaN`, was clamped to zero, and drew four square corners while the context's direct method rounded **only top-left**. Both pictures looked plausible and nothing threw. The documented reason said the context took only one radius; it already had a complete four-radius overload, including proportional scaling when adjacent corners do not fit. `Path2D::Op` now has a `RoundRectRadii` kind with four values in top-left, top-right, bottom-right, bottom-left order, and replay calls that existing overload — no second geometry. The recorder resolves the 1/2/3/4-value spreading rule, keeps bare/equal radii on the one-value kind, and records an empty sequence as `Rect` to match the direct binding. A broad direct-vs-path probe found elliptical `[x,y]` pairs are converted to zero by the direct binding; this phase matches that shared limitation instead of improving one route alone.

**Bite proof:** restoring Phase 426's exact recorder fails Part 1, dropping `[]` fails Part 4, swapping top-right/bottom-left fails Part 2.

**Closed by later phases:** Phase 454 added shared elliptical radii; Phase 466 made an explicit empty sequence a `RangeError`.

**Still open:** no flattened-path cache.

## Files

`include/litebird/render/Path2D.hpp`, `src/js/DomHtmlBindings.cpp`, `src/render/Canvas2D.cpp`, `tests/suites/443-path2d-roundrect-radii.cpp`

## Described in

[`docs/phases/443-four-radii-through-a-path.md`](docs/phases/443-four-radii-through-a-path.md), [`docs/findings/443-the-sequence-became-nan.md`](docs/findings/443-the-sequence-became-nan.md); HTML §4.12.5.1

## Note

When two exposed forms promise the same shape, use one as a **relational oracle** for the other before writing geometry. Here direct `roundRect` already had the complete answer. Compare all pixels, not only the centre or bounding box: losing the radii preserves both and a square rectangle looks reasonable. And probe the whole argument grammar — the first four-number fix still drew nothing for `[]` and disagreed on `[x,y]` pairs.
