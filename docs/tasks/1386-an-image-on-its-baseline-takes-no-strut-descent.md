# An image on its line's baseline is not counted in the line's ascent and descent, so the strut's descent under it is lost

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

## What a fix wants

A plain replaced inline box on the baseline contributes its bottom-margin-edge height to the
line's ascent, and its (zero) descent, exactly as an inline-block with no line of its own
does. The strut keeps its own descent. The picture's margins, the `text-align: center`
negative-margin case and the percentage-width case that `replaced_inline_needs_baseline`
already handles keep their present answers.

## Files

`src/layout/LayoutBox.cpp` (`layout_inline_formatting_context`: `fragment_baseline` and
`finish_line`), `tests/suites/`

## Described in

CSS 2.1 §10.8.1 (line height calculation; the inline replaced box is aligned by its bottom
margin edge); `docs/phases/1263-a-line-boxs-baseline-is-a-whole-pixel.md` (the same strut
for an inline-block, which does not cover images)

## Note

Start from `fragment_baseline`: a replaced image that `replaced_inline_needs_baseline`
does not select returns `std::nullopt`, and `finish_line` takes only its height into
`max_h`. Row 898's neighbours (`margin`, `width: 50%`) are measured as already right; this
is what the same picture's line does with the line itself.
