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

**Still open:**

- **A smaller font inside a short line.** At `line-height: 8px` in a 16px line,
  `<span style="font-size: 10px">x</span>` is 9px here and 10px in Chromium
  158. It is 9px on the pre-change tree too, so it is a rule of its own: the
  line's height is not simply the largest `line-height` on it, the browser
  floors it at the *fragment's* own content height where that is larger.
- **The table cell layout has its own `finish_line`** (`src/layout/FloatTableLayout.cpp`),
  and it was not measured or changed here.
- The same arithmetic decides what a *replaced* inline does to a short line;
  #1386 (Tern) holds the image-on-the-baseline question in this same function.

## Files

`src/layout/LayoutBox.cpp` (`finish_line`, the `height_ascent` of each fragment),
`tests/suites/1402-a-line-box-is-as-tall-as-its-struts-line-height.cpp`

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
