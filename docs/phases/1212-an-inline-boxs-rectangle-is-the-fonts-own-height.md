# Phase 1212 — an inline box's rectangle is its content area

Task: "An inline box's rectangle is as tall as its line-height, where Chromium
158 gives the font's own height"
(`docs/tasks/990-an-inline-boxs-rectangle-is-a-line-height-tall.md`).
Finding 1212; agent Egret.

## 1. What was wrong

An inline element's rectangle was the union of its line-box fragments, and a
fragment stood for the whole line box: `<span>one</span>` in a
`font: 10px/12px monospace` line reported `12px` by `18.0615px`, and the same
span with `line-height: 30px` reported `30px`, where Chromium 158 answers
`18.0625px` by `11px` for both. A `line-height` that moves a box was resizing
its rectangle, and an inline that painted its own background or border lost
its vertical padding and border out of the same rectangle (`12px` for a span
with `border-top: 2px; border-bottom: 4px` where Chromium has `17px`).

## 2. What Chromium does

Measured in `build/reference` — `@sparticuz/chromium` 158.0.8127.0, the build
CI measures with — for `font: 10px/12px monospace`, one line per case:

| the span | Chromium 158 | `main` |
| :--- | :--- | :--- |
| `<span>one</span>` | `0, 0`, `18.0625 x 11` | `0, 0`, `18.0615 x 12` |
| `line-height: 30px` | `0, 21`, `18.0625 x 11` | `0, 12`, `18.0615 x 30` |
| `line-height: 8px` (negative leading) | `0, 42`, `18.0625 x 11` | `0, 42`, `18.0615 x 8` |
| `padding: 3px 0` | `0, 51`, `18.0625 x 17` | `0, 51`, `18.0615 x 18` |
| `border-top: 2px; border-bottom: 4px` | `0, 64`, `18.0625 x 17` | `0, 66`, `18.0615 x 12` |
| `font: 20px/24px monospace` | `0, 78`, `36.125 x 24` | `0, 78`, `36.123 x 24` |
| a span holding a `12px` block | `0, 102`, `800 x 24` | `0, 102`, `800 x 24` |

The rule is CSS 2.1 §10.8.1's own: the content area is the face's ascent and
descent, half of the leading above it and half below, so `line-height` moves
the area and does not resize it. Two further facts are Chromium's and not the
standard's: the height is the ascent and the descent **each rounded to a whole
pixel** before they are added (the parts `FontRenderer::normal_line_height`
already rounds, Phase 1198's finding), and the rectangle's vertical edges are
**whole pixels, floored** — `9.5` is `9`, `4.5` is `4`, `39.96` is `40` — while
`x` and `width` stay fractional. That flooring is what a landed suite already
held: #1150's `padding-block: 4px` case wants the span's top at `4`, and its
content area is `0.5` into the line.

This also means the corpus cannot grade the case: `--dump-layout` prints an
`InlineBox` without geometry (`w=0 h=0`), so the reference diff would compare
nothing with Chromium's numbers. The page was written, measured with
`make reference-diff` (`7 of 15 boxes` wrong, all of them the harness reading
`0 x 0`), and taken out again; the numbers are pinned by relations in the
suite and by the probe in this phase.

## 3. What changed

`src/layout/LayoutTree.cpp`, one branch of the union of line-box fragments and
one helper above it:

- `inline_content_height(style)` — the face's ascent and descent at the
  element's font size, each `std::lround`ed and then added, which is
  `normal_line_height`'s rounding without the line gap.
- In the fragment walk, an `InlineNode`'s fragment becomes its content area:
  `y = floor(frag.y + (frag.height - content) / 2)`, `height = content`. The
  vertical padding and border are then added on top of that — for every
  painted inline and not only for a bare one, which is how a bordered span
  keeps its edges now that the fragment is no longer the line.

`src/layout/LayoutBox.cpp` was named in the task's file and did not need to
change: the fragment's place in the line is the line's business, and this row
is about the rectangle the element reports.

One landed suite held the old height for a case it was not about: #1175's
spans in `font: 16px/20px monospace` expected `20` (the line box) where
Chromium says `19` (15 + 4). Six expectations there are now `19`, and the
suite's own case `floatNeighbour` measures `40 0 38.53 19` in both engines.

## 4. Verified

- `make test` → `All 1087 engine test suites passed successfully!`, the new
  suite `an_inline_boxs_rectangle_is_the_fonts_own_height` among them. Six of
  its checks fail on `main`: the height of a span is not less than its line's,
  `line-height: 30px` does not keep it, the top of the box is not where the
  leading puts it, and a bordered span loses its edges.
- `python3 tools/reference/diff_reference.py --binary build/litebird` →
  `36 pages measured, 321 boxes graded: 36 pages agree with Chromium, 0 boxes
  disagree` — the same pages and boxes as `main`.
- `make reftests` → `502 pairs ... 365 agree, 137 disagree`, the same two
  numbers as `main`'s build: the rectangle a script reads is not what is
  painted.
- The probe, both engines, `font: 10px/12px monospace`: the seven cases of §2
  agree on every `y` and every `height`, and on every `width` within the
  letter's own measure (`6.02051px` against `6.03125px`).

## 5. Still open

- A line of two font sizes: `<span style="font: 20px/24px monospace">A</span><span>one</span>`
  puts the small span's top at `39` where Chromium has `40`. The engine's line
  baseline for the `20px` fragment is fractional (`39.46`), and making it a
  whole pixel is the inline formatting context's own rounding, not this
  rectangle's.
- `Range.getClientRects()` still answers an empty list where Chromium answers
  the text's rects — a row of its own.
- The painted band of an inline's background is still the line box
  (row 135), untouched here: this phase changed what the element *reports*,
  and `make reftests` shows the pixels are where they were.

The row of the table stays open, and the first of those is why: it is a corner
of the rectangle this phase set and not a corner of another task, and the file
says so. Its strike would also put `AGENTS.md` over the 80,000 it may weigh —
`80,192` on the merge with `main`, of which its 175 bytes are this pull
request's — so it waits for room, as row 161's does.
