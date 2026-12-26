# Finding 1422: the short line lost the fragments' extent

**Finding 1422.** A smaller inline font in a line with a short `line-height`
was one pixel too short, and its inline rectangle could be placed against the
wrong line height. Chromium 158 measures the reported `16px/8px` line with a
`10px` span as 10px; the unfixed engine measures 9px.

## Why

CSS 2.1 §10.8.1 allows negative half-leading. The strut's line-height box and
the smaller span's line-height box then have different top and bottom offsets
from their baselines. `finish_line` clamped each ascent into its own box and
took the largest ascent and descent separately. That is not the union of the
boxes: an edge outside one box can be the edge outside the other, and the
independent clamp discards it.

The engine also kept fractional face ascent/descent values where Chromium
rounds each component to a whole pixel before applying the leading. Finally,
the inline content rectangle used the finished line height for its half-leading;
with mixed font sizes that is a different box from the inline element's own
line-height box.

## What Phase 1422 changed

`FontRenderer::css_baseline_offset` rounds ascent and descent separately.
`LayoutBox::finish_line` measures the union of the baseline-aligned extents on
the baseline-only text path, while retaining the previous clamped path for the
other fragments and the Phase 1402 guards. `LayoutTree.cpp` uses the inline
box's own used `line-height` for its content-area half-leading.

The regression covers the reported case, same-size and larger fonts, explicit
child line-heights, a block child, an atomic inline, and parent line-heights
of 0, 1, and 8px. The saved browser probe covers 140 mixed-font combinations
plus 10 plain-strut controls and compares line height, span top, and span
content height.

## Verification

The final suite fails on the unfixed source with exit 2 and passes on the
fixed source. The related Phase 1402, 1253, 1212, 1198, and 1386 suites pass.
The full normal run passes all **1238 engine suites** and **114 cross-origin
checks, 0 failures**.

The saved `docs/probe-1422/` browser and engine outputs have empty diffs:
**150/150 grid lines**, **12/12 short-line cases**, and **3/3 two-sibling-font
cases**. The landing-style trial reports **111 mended, 0 lost** on the grid,
**7 mended, 0 lost** on the short probe, and **3 mended, 0 lost** on the sibling
probe. No table-cell or replaced-inline arithmetic was changed; the saved
Phase 1386 engine probe outputs are unchanged.

## Still open

The table-cell `finish_line` and the replaced-inline vertical-align questions
remain outside this phase, as recorded in [Phase 1422](../phases/1422-a-smaller-font-in-a-short-line.md).
