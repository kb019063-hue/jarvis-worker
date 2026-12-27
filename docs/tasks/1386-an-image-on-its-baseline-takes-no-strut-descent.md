# A picture on `middle` or `text-bottom`, and a text baseline in a 20px/24px line, differ from Chromium

Found on 16 November 2026 while row 898 (an image's margin and percentage width) was
re-measured on `main` at `2b9a8ac`: the picture's own line box is shorter than Chromium's,
by the strut's descent below the baseline.

A replaced inline `img` that is on the baseline (`vertical-align: baseline`, the default)
sits with its bottom margin edge on the baseline (CSS 2.1 §10.8.1). Its height is above
the baseline, and the line box must reach down to the strut's descent under it. Here
`fragment_baseline` returns nothing for a plain picture, so the picture is left out of
the line's ascent and descent: it lifts the line's height only, and the strut's descent
is not added. The result is the strut's line for a short picture and the picture's height
for a tall one, never the sum.

Measured in `font: 16px/20px monospace` (line-height 20px, strut baseline 15px, descent 5px)
in a block 300px wide, one `<img>` of width 20px in a `div`, with the height given, and the
line height of the `div`'s own text. `div` height is the line box. Chromium 158.0.8127.0
(`tools/watch/chrome.sh`) against `main` at `2b9a8ac` (`build/litebird --run-script`):

| font, the picture (height) | Chromium 158 | `main` `2b9a8ac` |
| :--- | :--- | :--- |
| `16px/20px`, `height:20px` | 25 | 20 |
| `16px/20px`, `height:10px` | 20 | 20 |
| `16px/20px`, `height:40px` | 45 | 40 |
| `16px/20px`, `height:20px`, `margin-bottom:20px` | 45 | 40 |
| `16px/20px`, `height:20px`, `margin-top:20px` | 45 | 40 |
| `10px/12px`, `height:10px` | 13 | 12 |
| `10px/12px`, `height:5px` | 12 | 12 |
| `20px/10px`, `height:20px` | 20 | 20 |
| `16px/20px`, `height:20px`, `vertical-align: bottom` | 20 | 20 |
| `16px/20px`, `height:20px`, `vertical-align: top` | 20 | 20 |
| `16px/20px`, `height:20px`, `vertical-align: middle` | 20.5 | 20 |
| `16px/20px`, `height:20px`, `vertical-align: text-bottom` | 21 | 20 |

The first four rows are the bug: a picture on the baseline loses the strut's 5px (or 1px
at `10px/12px`) under it. The two `vertical-align` rows at the bottom are not baseline
pictures and are listed for whoever looks; the `middle` and `text-bottom` rows are still
open here (they are a half-pixel and a pixel off, from the x-height that `middle` uses).

Phase 1386 fixed the picture on its baseline (a plain `ImageNode` that is not block-level
now contributes its height, and the strut keeps its descent).

**Done in Phase 1425** ([phase](docs/phases/1425-a-picture-on-middle-or-text-bottom-is-measured.md),
[finding](docs/findings/1425-the-middle-and-text-bottom-offsets-round-differently.md)). Two causes,
both fixed:

- A picture with `vertical-align: middle` or `text-bottom` was centred in the line, or put on
  its bottom. It is now placed at its extent above the baseline: `middle` puts its midpoint
  half an x-height (the `decoration_lines` x-height, 9px at 16px and 6px at 10px) above the
  baseline, and `text-bottom` puts its bottom edge the font's rounded descent below it. The
  line reaches as far as that extent.
- The text baseline of a line took the raw ascent and descent. Chromium rounds each to a whole
  pixel first. At 14px/20px that is 15 (was 14), 20px/24px 19 (was 18), 40px/52px 40 (was 39).

Measured against Chromium 158 (suite 1425, 256 cases: `middle` and `text-bottom` at
every picture height 1 to 44 in 16px/20px and 10px/12px, the baseline sizes, and text beside
the picture): `diff chrome.out engine.out` is empty. `make test` passes (1238 suites PASSED, with the
probe's own suite). `make reference-diff` is 36 pages and 321
boxes, 0 disagree. `make render-conformance` passes. The web-platform-tests reftests have the
same 134 disagreeing pairs as the ledger records, and no others.

- **Done in Phase 1426** ([phase](../phases/1426-a-text-baseline-in-a-line-sits-where-chromium-puts-it.md),
  [finding](../findings/1426-the-baseline-took-the-unrounded-face.md)): the text baseline of a
  `20px/24px` line is 19 here as in Chromium 158, from rounding the face's ascent and descent
  before the leading is taken. A picture on that baseline follows it.

Still open: nothing in this row.

## Files

`src/layout/LayoutBox.cpp` (`fragment_baseline` in `layout_inline_formatting_context`),
`tests/suites/1386-…cpp`.

## Described in

CSS 2.1 §10.8.1 (the inline replaced box is aligned by its bottom margin edge);
`docs/phases/1386-an-image-on-its-baseline-takes-the-strut-descent.md`,
`docs/findings/1386-the-strut-descent-under-a-picture-was-lost.md`.
