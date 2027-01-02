# Font-relative object-position values kept their text

## What was wrong

`object-position` had a computed-value path for viewport units, but `ch`, `ex`, and `lh` were not resolved from the chosen face. The declaration path also lacked `lh` in `is_length_unit`, so `1lh 0` could be changed to `1ex 0px` instead of remaining `1lh 0px`. The result was a computed value that disagreed with Chromium 158 even though the declaration grammar accepted the other two units.

## Resolution

Phase 1790 adds `lh` to the length grammar and resolves `ch`, `ex`, and `lh` in `position_resolved`. The implementation uses `FontRenderer::glyph_advance_px` for `ch`, the hinted decoration metric for a resolved non-italic face (and the unhinted outline otherwise) for `ex`, and the computed or normal line height for `lh`. It computes those metrics once per position read and handles them inside math expressions as well as simple components.

The helper walks ancestor blocks to distinguish an author or UA font declaration from an unstyled element. This matters because an unstyled element uses the renderer's default face, while an inherited `font: 16px/20px serif` declaration uses the selected serif face and its 20px line height.

## Verification

The exact Chromium 158.0.0 readings and the engine readings now agree:

| fixture | `1ch 0` | `1ex 0` | `1lh 0` |
| --- | --- | --- | --- |
| unstyled | `10.1797px 0px` | `8.75px 0px` | `19px 0px` |
| `font: 16px/20px serif` | `10.1797px 0px` | `9px 0px` | `20px 0px` |

The focused suite also checks `1ch 1ex`, `calc(1ch + 5px)`, `calc(1ex + 5px)`, `calc(1lh + 5px)`, `min(1ch, 20px)`, `right 1ch bottom 0`, `calc(1ch + 1ex)`, and `calc(1lh + 1ch)` in both fixtures. `make -j2 suite SUITE=tests/suites/1790-object-position-font-metrics.cpp` passes 1 suite, and the existing object-position suites pass.

## Still open

This is not a general font-metric resolver for every property. Other computed-length readers, the separate `background-position` task, and unmeasured font fallback cases remain open.
