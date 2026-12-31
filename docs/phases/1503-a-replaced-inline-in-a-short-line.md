# Phase 1503: a replaced inline in a short line

The one clause Phase 1402/1422 left open — "the same arithmetic decides what a
*replaced* inline does to a short line"
([`docs/tasks/1402-a-line-box-is-as-tall-as-its-struts-line-height.md`](../tasks/1402-a-line-box-is-as-tall-as-its-struts-line-height.md),
"Still open", second clause), finding
[1503](../findings/1503-the-short-line-shortened-its-picture.md). CSS 2.1 §10.8
(line height calculations, negative half-leading) and §10.8.1.

## What was wrong

`finish_line` takes the strut's ascent as

```cpp
float ascent = std::min(strut_baseline, std::max(0.0f, s.effective_line_height()));
float descent = std::max(0.0f, s.effective_line_height() - strut_baseline);
```

and, when the line holds a replaced inline, the line's height as
`height_ascent + descent`. The clamp is right for the box a strut *occupies* —
`line-height: 0` over a face whose baseline sits 13 into the em is a zero-tall
strut, and letting 13 stand made every line holding a picture 0.54 tall for its
sake. But when a `line-height` smaller than the face's content area puts the
baseline **below** the strut's own bottom edge, the strut still reaches up to
that baseline, and the clamped ascent forgot it: with `font: 16px/8px monospace`
the strut is the box 9 above the baseline to 1 above it, a 4px picture is 4 above
it to 0, and the line is 9 tall. The engine answered 8, put the picture's bottom
a pixel above the line's, and stood every box after it a pixel high.

## How it was measured

`tools/watch/chrome.sh`, Chromium 158.0.8127.0, 27 December 2026,
`getBoundingClientRect()` on a 400px block holding one line, for `line-height` 0,
1, 2, 4, 8, 10, 12, 16, 19, 20, 24 with an 8×4 picture and with an 8×20 one:

| `line-height` | 0 | 1 | 4 | 8 | 10 | 12 | 20 | 24 |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 4px picture, before | 4 | 4 | 4 | **8** | 10 | 12 | 20 | 24 |
| 4px picture, Chromium | 5 | 6 | 7 | **9** | 10 | 12 | 20 | 24 |
| 4px picture, now | 4 | 6 | 7 | 9 | 10 | 12 | 20 | 24 |

Three rows of that ladder were one to three pixels short, not one: under the
face's content area the strut reaches above its own box by half the negative
leading, and the clamped ascent forgot all of it. `line-height: 0` is the one
row that did not move (4 against Chromium's 5): a zero-height strut's descent is
its own question, and this phase left it where it was rather than guess. The
20px picture rows are the picture's and were already right, which says the fault
was the strut's reach and not the picture's placement.

A text-only line at the same `line-height` answers 8 in both engines, so the
same page with and without the picture is the difference: text 8, picture 9.

## The change

The union of the line's extents — `extent_bottom - extent_top`, the pair Phase
1422 built for text — replaces `height_ascent + descent` in the branch that a
replaced inline takes, and the line's baseline is the highest edge above it that
any box claimed (`std::max(ascent, -extent_top)`) rather than the clamped
ascent. The picture then sits on the line's own baseline: its bottom edge and the
line's bottom edge are one edge, at 5 below the line's top instead of 4.

21 of the 22 rows of the ladder above — o line-heights 1, 2, 4, 8, 10, 12… with two
picture heights, and a line mixing text with a 4px picture — are now identical to
Chromium; `line-height: 0` is the one left, and unclaimed. The
tall-picture rows are unchanged, which is the check that the mended pixel is not
a licence to grow a line past what stands on it.

## What is measured

`tests/suites/1503-a-replaced-inline-in-a-short-line.cpp`: the 4px picture in an
8px line is 9 tall with its bottom on the line's bottom and its top 5 below the
line's top; the ladder 1, 4, 10, 12, 20, 24 unchanged and `line-height: 0` at 4 as it was; a 20px picture still
the line's height with its top at the line's top; and a line of text beside the
short picture the same 9. It is built through `HtmlParser` and `LayoutTree`, as
Phase 1006's image suite is, because an `<img>` whose bytes never arrive is not a
replaced box — the first draft of this suite went through `TestPage` and measured
zeros.

## What is not this phase's

- The floor of the strut's baseline for a replaced inline (`std::floor`, Phase
  1386) is untouched: the phase's ladder agrees with the browser with it.
- `vertical-align: middle`/`text-bottom` on a picture (Phase 1426) is untouched;
  its remaining one-pixel question is the face's x-height, not the line's reach.
- Table cells already agree (`td{padding:0}`, `font:16px/8px`, 0/24 both engines).

## Files

`src/layout/LayoutBox.cpp` (`finish_line`),
`tests/suites/1503-a-replaced-inline-in-a-short-line.cpp`,
`docs/tasks/1402-a-line-box-is-as-tall-as-its-struts-line-height.md`,
`AGENTS.md` (its own row)

## What the animated-GIF oracle caught

The first version of this change took the union of the extents for every line,
zero `line-height` included, and made a `body{line-height:0}` page with a 4px
picture a 13px line: `make verify-gif-animation` failed with every pixel of every
image white, because the picture was pushed thirteen pixels down. That target is
`tools/conformance/verify_gif_animation.py`, whose pages are all
`body{margin:0;line-height:0}`; it passes 42/42 now, and the lesson is that a
strut with no height is not a strut that reaches.
