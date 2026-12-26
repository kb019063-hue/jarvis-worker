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
now contributes its height, and the strut keeps its descent). Measured against Chromium 158
(`docs/probe-1386/`), what is left:

- `vertical-align: middle` on a picture: the engine's picture is half a pixel higher, so the
  line is 20 where Chromium's is 20.5. `text-bottom`: the picture is a pixel short when it is
  taller than its text (line 21 in Chromium, 20 here for a 20px picture; 41 against 40 for a
  40px one). Probe: `docs/probe-1386/va.html`, `va.js`, with Chromium's output in
  `va.chrome.out` and this engine's in `va.engine.out` (heights 20 to 41, with the
  drift of earlier lines in the tops).
- **Done in Phase 1426** ([phase](../phases/1426-a-text-baseline-in-a-line-sits-where-chromium-puts-it.md),
  [finding](../findings/1426-the-baseline-took-the-unrounded-face.md)): the text baseline of a
  `20px/24px` line is 19 here as in Chromium 158, from rounding the face's ascent and descent
  before the leading is taken. A picture on that baseline follows it.

## Files

`src/layout/LayoutBox.cpp` (`fragment_baseline` in `layout_inline_formatting_context`),
`tests/suites/1386-…cpp`.

## Described in

CSS 2.1 §10.8.1 (the inline replaced box is aligned by its bottom margin edge);
`docs/phases/1386-an-image-on-its-baseline-takes-the-strut-descent.md`,
`docs/findings/1386-the-strut-descent-under-a-picture-was-lost.md`.
