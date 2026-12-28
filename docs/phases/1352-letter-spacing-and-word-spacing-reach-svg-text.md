# Phase 1352: `letter-spacing` and `word-spacing` reach SVG `<text>`

Roadmap: `ROADMAP.md` Wave 1, row 1's text list, through the task Phase 1320
filed for what it left: [`docs/tasks/1320-the-rest-of-the-two-word-separations.md`](../tasks/1320-the-rest-of-the-two-word-separations.md),
the SVG half.
Failing [finding 1352](../findings/1352-svg-text-read-neither-word-separation.md).

## What was wrong

Phase 1320 made both properties reach the width layout measures and the pen the
painter moves, for CSS text. SVG text is a separate drawing path:
`src/render/SvgRenderer.cpp` builds its own `SvgStyle` from the element's
presentation attributes and its `style` attribute, and `apply_style_property`
knew neither property — so the declaration was dropped before anything could
read it. The element shapes and paints through a private
`CanvasRenderingContext2D`, whose `letterSpacing`/`wordSpacing` are the **Canvas**
attributes of Phase 417, a different rule that was also only half applied.

Measured 22 December 2026 on the tree of Phase 1325, from the engine's own PNG
path, and in Chromium 158.0.0 through `tools/watch/chrome.sh`, `<text>` at 40px
DejaVu Sans:

| text | declaration | before (ink columns) | Chromium 158 |
| :--- | :--- | :--- | :--- |
| `AB` | — | 10–61 | 54.813 |
| `AB` | `letter-spacing: 40px` | 10–61 | 134.813 |
| `AB` | `letter-spacing: -10px` | 10–61 | 34.813 |
| `A B` | `word-spacing: 39.5px` | 10–114 | 107.031 |
| `AB`, `text-anchor=end`, x=400 | `letter-spacing: 40px` | rect x 345.188 | 265.188 |
| `AB`, `text-anchor=middle`, x=200 | `letter-spacing: 40px` | rect x 172.594 | 132.594 |
| `AB<tspan>CD</tspan>` | `letter-spacing: 40px` | 272.844 as `ABCD` | 272.844 |

The word-spacing row was reaching the ink by accident — the context kept the
`wordSpacing` of whatever had run before it — and the letter spacing reached
nothing.

## The rule, as Chromium reads it

SVG 2's text layout model is CSS text layout, and Chromium follows it exactly as
Phase 1320 read the CSS rule:

- **A gap after every typographic character, the last one included.** `AB` at
  40px of spacing is `54.813 + 80`, not `+40`. The trailing gap is in the
  advance and not in the ink.
- **A space takes the word spacing as well**, on top of the letter spacing.
- **`text-anchor` is the whole advance**: `end` at x=400 sits 80 left of the
  unspaced rect and `middle` 40, because the trailing gap is counted.
- **A `<tspan>` inherits it**, and the run after it starts past the gap:
  `AB<tspan>CD</tspan>` and `ABCD` measure the same.
- **`em` is the element's own font size**, whatever order the two declarations
  are written in.
- Canvas 2D keeps its own, different rule — the gap *between* characters — and
  that is not this phase's to change.

## What changed

- `src/render/SvgRenderer.cpp`:
  - `SvgSpacing` holds a declaration in the two parts a computed value has — the
    pixels it is and the multiple of the element's own font size — so `1em`
    resolves at use, independently of whether `font-size` was written before it.
  - `parse_svg_spacing` reads `normal`, unitless lengths, `px`, `em`, `%` (a
    share of the font size) and the absolute units; `letter-spacing` and
    `word-spacing` join `apply_style_property` and the presentation-attribute
    list `resolve_element_style` walks.
  - `set_svg_canvas_font` hands the context the element's spacing along with the
    font, so the ink is spaced; `paint_text_segment` now sets that state per
    segment, which also stops a chunk of mixed styles from painting every
    segment in the last segment's face.
  - `svg_text_advance` corrects the context's Canvas advance to the CSS one: the
    last character's gap (letter spacing, and word spacing when it is a space)
    and a word spacing the context skips on a leading space. Every measurement
    of a text run, a glyph on a path and a turned glyph goes through it, so the
    pen, `text-anchor` and a following `<tspan>` all follow the CSS rule.
- `src/render/Canvas2D.cpp` — `apply_text_spacing` put each character's gap on
  that character's own last glyph, where the pen has already passed it; the gap
  now goes on the glyph that ended the character before, which is the glyph whose
  advance carries the pen to the next one. `measureText` answers what it did
  (the total advance is the same), and the ink is where Canvas 2D draws it.
- `tests/suites/1352-letter-spacing-and-word-spacing-reach-svg-text.cpp` — one
  suite, which fails on the tree of Phase 1325 at its first ink assertion
  (`spaced.second - plain.second == 40`), and holds: the gap on an ink pair, a
  negative, `em` in both declaration orders, the presentation attribute against
  the `style` attribute, word spacing on a space, `end` and `middle` anchors, a
  `<tspan>`'s inheritance and the run after it, the same text through layout and
  paint, and the Canvas 2D gap landing between the letters.

## How it was verified

    make suite SUITE=tests/suites/1352-letter-spacing-and-word-spacing-reach-svg-text.cpp
        1 suite, PASSED (and the same file fails on the tree of Phase 1325)
    make -j2 test
        1194/1194 engine test suites, 114 cross-origin checks, 0 failures
    make -j2 diff-computed diff-declarations diff-style-api
        2646 / 5930 / 4340 graded answers, 0 disagreements, 0 unanswered,
        empty ledgers
    make reference-diff
        36 pages measured, 321 boxes graded, 36 agree, 0 disagree
    make render-conformance
        89/89 and 41/41 pages match their reference pixels,
        Canvas toDataURL 45016/45016
    python3 tools/ci/check_docs.py
        0 failures

The suite asserts the x-advance differences, which are exact pixels, and not
the absolute ink: the host's DejaVu Sans is not Chromium's, so `AB` is 54.8046875
px here and 54.813 there. The anchor cases are the ones that tell the CSS rule
from the Canvas one — 80 and 40 columns, where the Canvas advance would move them
40 and 20 — and the last case is the ink of a Canvas 2D `fillText`, where the
engine moved `C` by 20 where Chromium moves it by 40.

## Still open

- Ligature suppression: CSS Text 3 §3.1 turns common ligatures off under a
  non-zero letter spacing, and the shaper still applies whatever
  `font-variant-ligatures` and `font-feature-settings` ask for.
- The terminal renderer keeps one character per cell, so the spacing of the
  characters before it cannot move one; whether a cell widens or the glyphs that
  no longer fit are dropped is a decision nobody has made.
- SVG presentation properties are read from attributes and the `style`
  attribute only: a `<style>` rule for `letter-spacing`, `font-size` or `fill`
  reaches no SVG element at all
  ([task](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md)).
- An SVG `<text>`'s own `getBoundingClientRect()` answers 0 and its
  `Range.getClientRects()` nothing, which is a different door.
