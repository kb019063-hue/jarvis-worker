# A line box is as tall as its strut's line-height, not as the face's ink

**Phase 1402** ([phase](../phases/1402-a-line-box-is-as-tall-as-its-struts-line-height.md),
[finding](../findings/1402-the-line-took-its-height-from-the-baseline.md)) makes
a line box as tall as the `line-height` the page asked for. A `line-height`
smaller than the face's content area gives negative half-leading, so a text
box's baseline sits below its own bottom edge; `finish_line` grew the line's
ascent to that baseline, so `font: 16px/8px monospace` was a 9px line on this
sandbox and `line-height: 0` a 5px one, where Chromium 158 answers 8 and 0 — and
every box after stood a pixel low. The height now takes each fragment's baseline
clamped into the fragment's own box; the line's reported baseline keeps the true
value, which is where the text is painted.

Measured 23 December 2026 through `tools/watch/chrome.sh`. `lh` 0, 1, 4, 8, 10,
12, 16, 19, 20, 24 answered `5 6 7 9 10 12 16 19 20 24` before and answer the
line-height after; a two-line 40px block is 16 where it was 18.

**Phase 1422** ([phase](../phases/1422-a-smaller-font-in-a-short-line.md),
[finding](../findings/1422-the-short-line-lost-the-fragments-extent.md)) finishes
the smaller-font clause. The line now takes the union of the baseline-aligned
line-height boxes instead of independent clamped ascent/descent values, and the
face metrics are rounded before half-leading. The inline content rectangle uses
its own used line-height when a different font makes the line taller. The
reported 10px span in a 16px/8px line is now 10px, and the saved browser probe
agrees on all 150 grid lines and all 12 short-line cases.

**Still open:**

- **The table cell layout has its own `finish_line`** (`src/layout/FloatTableLayout.cpp`),
  and it was not measured or changed here.
- ~~The same arithmetic decides what a *replaced* inline does to a short line.~~
  **Done in Phase 1503** ([phase](../phases/1503-a-replaced-inline-in-a-short-line.md),
  [finding](../findings/1503-the-short-line-shortened-its-picture.md)): the line
  takes the union of its boxes' extents rather than a clamped ascent plus a
  descent, and its baseline is the highest edge a box claimed, so a 4px picture
  in a `font:16px/8px monospace` line is 9 tall as Chromium 158 answers, and 22
  of 22 ladder rows (two picture heights, ten line-heights, one mixed line)
  agree. #1386 (Tern) holds the image-on-the-baseline question in this same
  function and is untouched.

## Files

`src/layout/LayoutBox.cpp` (`finish_line`, the `height_ascent` of each fragment),
`src/layout/LayoutTree.cpp` (the inline content area's half-leading),
`src/render/FontRenderer.cpp` (`css_baseline_offset`),
`tests/suites/1402-a-line-box-is-as-tall-as-its-struts-line-height.cpp`,
`tests/suites/1422-a-smaller-font-in-a-short-line.cpp`,
`docs/probe-1422/`

## Described in

CSS 2.1 §10.8 (line height calculations: half-leading may be negative),
§10.8.1; [Phase 1253](../phases/1253-an-inline-boxs-content-area-stands-in-its-half-leading.md)
(the content area's place in the half-leading);
`docs/tasks/990-an-inline-boxs-rectangle-is-a-line-height-tall.md` (row 113, whose
Still open clause this is)

## Note

The oracle is `getBoundingClientRect().height` of a block holding one line:
`font: 16px/<lh>px monospace` for `<lh>` from 0 to 24, and the same at four font
sizes. Every expectation is a line-height, never a face metric, so the suite
answers the same on CI's monospace as on this sandbox's.
