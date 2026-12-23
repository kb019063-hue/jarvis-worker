# Phase 1320: `letter-spacing` and `word-spacing` reach the width and the paint

Roadmap: `ROADMAP.md` Wave 1, row 1's text list, where both were named as open.
Failing [finding 1320](../findings/1320-the-two-word-separations-were-never-read.md).

## What was wrong

Two properties the cascade already knew. `letter-spacing` is in the property
lists of `src/css/CssParser.cpp` and `src/css/StyleResolver.cpp`, both are in
the inherited set, and `src/js/DomStyleBindings.cpp` answers both through a
`ValueKind::Length` rule — which is why `diff-computed`, `diff-style-api` and
`diff-declarations` were green and had nothing to say. **Nothing in layout or
paint read either one.** `ComputedStyle` had no field for them, so a
declaration reached `getComputedStyle` and stopped there.

Measured on `main` `85b1881` and in Chromium 158.0.0 with
`tools/watch/chrome.sh`, both reading `getBoundingClientRect().width` of an
inline-block holding the text:

| text | declaration | before | Chromium 158 |
| :--- | :--- | :--- | :--- |
| `abc` | — | 35.947265625 | 35.953125 |
| `abc` | `letter-spacing: 10px` | 35.947265625 | 65.953125 |
| `abc` | `letter-spacing: -2px` | 35.947265625 | 29.953125 |
| `abc` | `letter-spacing: 10.5px` | 35.947265625 | 67.453125 |
| `abc` | `letter-spacing: 0.5em` (20px font) | 35.947265625 | 65.953125 |
| `abc` | `letter-spacing: calc(5px + 5px)` | 35.947265625 | 65.953125 |
| `abc` | `letter-spacing: 10%` | 35.947265625 | 41.953125 |
| `a b c` | — | 48.662109375 | 48.671875 |
| `a b c` | `word-spacing: 20px` | 48.662109375 | 88.671875 |
| `a b c` | `letter-spacing: 3px; word-spacing: 20px` | 48.662109375 | 103.671875 |
| `a b` | `word-spacing: 50%` | 31.30859375 | 41.3125 |
| `ab<b>cd</b>` | `letter-spacing: 10px` on the parent | 88.642578125 | 88.65625 |

The engine's own face puts `abc` at 35.947265625px where Chromium's puts it at
35.953125px, so the widths are not comparable and the **differences** are: the
spacing is exact px whatever the host's typeface says about the glyphs.

## The rule, as Chromium reads it

- **A space after every character, the last one included.** `abc` at
  `letter-spacing: 10px` is 30px wider, not 20: the pen is moved past the last
  glyph and the ink is not. That is where Canvas 2D differs — `ctx.letterSpacing`
  is the spacing *between* characters, and `abc` there is 20px wider (its own
  rule, Phase 417, unchanged).
- **A space takes both.** `a b c` at `letter-spacing: 3px; word-spacing: 20px`
  is 5 characters × 3 + 2 spaces × 20 = +55.
- **A negative is a value.** `-2px` on `abc` is 6px narrower.
- **A percentage is a share of the element's own font size**, resolved at
  computed-value time: `10%` under a 20px font is 2px a character (+6 on
  `abc`), `word-spacing: 50%` is 10px. `getComputedStyle` keeps answering the
  share as written (`"10%"`, `"50%"`), which is what Chromium does and what
  this engine already did — so the answered text is not this phase's to change.
- **`em` is the element's own font size**, so a nested `<span>` with
  `font-size: 40px` under a 10px `letter-spacing` on its parent keeps the 10px
  the parent computed.

## What changed

- `include/litebird/css/StyleResolver.hpp` — `ComputedStyle::letter_spacing_px`
  and `word_spacing_px`, both zero for `normal`.
- `src/css/StyleResolver.cpp` — the two properties in `apply_longhand` (length,
  `em`, `calc()`, a share of the element's own font size; `initial`/`unset` are
  0 and `inherit` keeps the copy), the fields in `hash()`, in the copy taken
  from the parent, in the interned inherited copy, and in the `all: unset`
  restore. They are part of `hash()` for the reason `font-kerning` is: two
  styles that differ only there measure to different widths and may not share
  a cached style.
- `include/litebird/render/FontRenderer.hpp`, `src/render/FontRenderer.cpp` —
  `measure_text` and `draw_text` take the two separations, and one function,
  newly public as `FontRenderer::apply_char_spacing`, applies them to the
  shaped run: the character boundary is the shaper's own (`is_mark`), a space
  is U+0020, and `after_last` is the one thing the CSS and Canvas callers do
  differently. Measured and painted by the same call, so the box is sized for
  the ink that lands in it. `MeasureKey` carries both.
- `src/layout/LayoutBox.cpp`, `src/layout/FloatTableLayout.cpp` — every place
  that measures CSS text passes the run's own style's two values: the legacy
  `layout_text` space/word/line measurements, the inline formatting context's
  space and word items, the bidi word and piece measurements, list markers, and
  the intrinsic widths (`longest_word_width`'s widest word, `max_content_width`'s
  space and words). The intrinsic sizes matter: without them an inline-block's
  *box* kept the unspaced width while its *line* was spaced, which is exactly
  how the negative case looked before the two were made to agree.
- `include/litebird/render/PaintCommand.hpp`, `src/render/PaintCommand.cpp`,
  `src/render/BitmapRenderer.cpp` — `DrawTextCommand` carries
  `letter_spacing`/`word_spacing` the way it carries `font-kerning`, every site
  that builds one from a style fills them, and the renderer hands them to
  `draw_text`.

## The oracle, after

Every row of the table above now differs from Chromium by the same amount the
plain text does (0.005859375px, the face's own difference):

| text | declaration | after | Chromium 158 | difference from the plain run |
| :--- | :--- | :--- | :--- | :--- |
| `abc` | `letter-spacing: 10px` | 65.947265625 | 65.953125 | +30 in both |
| `abc` | `letter-spacing: -2px` | 29.947265625 | 29.953125 | −6 in both |
| `abc` | `letter-spacing: 10.5px` | 67.447265625 | 67.453125 | +31.5 in both |
| `a b c` | `word-spacing: 20px` | 88.662109375 | 88.671875 | +40 in both |
| `a b c` | `letter-spacing: 3px; word-spacing: 20px` | 103.662109375 | 103.671875 | +55 in both |
| `a b` | `word-spacing: 50%` | 41.30859375 | 41.3125 | +10 in both |
| `abc` | `letter-spacing: 10%` | 41.947265625 | 41.953125 | +6 in both |
| `ab<b>cd</b>` | `10px` on the parent | 88.642578125 | 88.65625 | as before |

The paint agrees with the measure: rendering `AB` at `font-size: 40px` from
the engine's own PNG path, the ink's right edge moves from column 51 to column
91 with `letter-spacing: 40px` — the one gap between the two glyphs — and the
left edge does not move, which is what a pen moved between characters and
after the last one looks like.

## What is left

Written down as [a task](../tasks/1320-the-rest-of-the-two-word-separations.md),
because the table has no room and the work is not this row's:

- **SVG `<text>` does not read either property.** Measured here: ink 50px
  wide at `letter-spacing: 40px` and 50px without it. `SvgRenderer` shapes and
  measures through a Canvas context whose `letterSpacing` is Canvas 2D's own
  attribute, not the element's computed style. (Its `getBoundingClientRect`
  answers 0 and `Range.getClientRects()` answers nothing at all, which is an
  older gap of that element and not this one's.)
- **The terminal renderer keeps its grid.** A cell is a character there, so
  spacing does not move the ones after it; the bitmap and web renderers both
  follow the pen.
- **Ligature suppression is not measured.** CSS Text 3 says a non-zero
  letter spacing disables common ligatures; this phase did not read what
  Chromium 158 does with `fi` at `letter-spacing: 1px`, so nothing was changed
  on that account, and the shaper keeps its ligature flags.

## Checks

- `make suite SUITE=tests/suites/1320-letter-spacing-and-word-spacing-reach-the-line.cpp`
  — passes (four blocks: the computed px and inheritance; the widths layout
  measures, as differences; the paint, from the display list and the ink; and
  the doors that already worked — `getComputedStyle`'s text and Canvas 2D's
  own between-characters rule). On `main` the suite does not compile: the two
  fields and the command's two members it asserts did not exist, and the
  before column of the table above is what the width block would have failed
  on.
- `make -j2 test` — 1178/1178 suites and 114 cross-origin checks, after `main`
  was merged in (Phase 1325's `font_width_class()` sits at the same
  `measure_text`/`draw_text` sites these two arguments do, and both are
  passed there).
- `diff-computed` 2646 graded answers, `diff-declarations` 5930, `diff-style-api`
  4340 — 0 disagreements, empty ledgers.
- `make reference-diff` — 36 pages, 321 boxes, 0 disagree.
- `make render-conformance` — 86/87 reftest pages (1 recorded), 41/41 body
  origin, Canvas `toDataURL` 45016/45016.
- `check_docs`, `check_suites`, `check_numbers` — 0 failures.
