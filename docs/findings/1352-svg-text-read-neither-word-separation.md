# Finding 1352: SVG `<text>` read neither word separation, and Canvas 2D put the gap after the wrong character

Phase 1320 carried `letter-spacing` and `word-spacing` into CSS text: the width a
line is measured at and the pen the painter moves. SVG `<text>` was not part of
that pass, and could not have been: `src/render/SvgRenderer.cpp` builds its own
`SvgStyle` from the element's presentation attributes and its `style` attribute
(`resolve_element_style` → `apply_style_property`), and neither property was in
that grammar. The element shapes and paints through a private
`CanvasRenderingContext2D`, whose `letterSpacing`/`wordSpacing` are the **Canvas**
attributes of Phase 417 — a different rule, and one that was only half applied.

Measured 22 December 2026 on the tree of Phase 1325, from the engine's own PNG
path (`build/litebird --render-png`), and in Chromium 158.0.0 through
`tools/watch/chrome.sh`, on `<text>` at 40px DejaVu Sans:

| text | declaration | engine ink, before | Chromium `getComputedTextLength` |
| :--- | :--- | :--- | :--- |
| `AB` | — | columns 10–61 | 54.813 |
| `AB` | `letter-spacing: 40px` | columns 10–61 | 134.813 |
| `AB` | `letter-spacing: -10px` | columns 10–61 | 34.813 |
| `A B` | `word-spacing: 39.5px` | columns 10–114 | 107.031 |

The word spacing was reaching the ink already — not through the element's style,
but because `paint_text_segment` handed the context a font and nothing else, and
the context's `wordSpacing` happened to be inherited from whatever ran before it.
The letter spacing reached nothing at all.

**The second defect is the interesting one.** `CanvasRenderingContext2D::apply_text_spacing`
applied a character's gap to the advance of that character's own last glyph.
The pen reaches the next glyph through the advance of the glyph **before** it, so
the gap landed one character late: `ABC` at `letterSpacing: 20px` painted the
first gap between `B` and `C` and the last one past the trailing edge, where the
ink of `C` should have moved 40px and moved 20. `measureText` was right in every
case — the total advance is the same either way — which is why every suite and
every differential that asked the *number* was green, and only a picture shows
it. The same call is what SVG text needed, so this phase could not reach the ink
without fixing it.

The rule Chromium reads for SVG text is the CSS one Phase 1320 established, not
Canvas 2D's: a gap after every typographic character, the last one included, a
space taking the word spacing as well, and `text-anchor` centring or ending on
that whole advance — `AB` at `letter-spacing: 40px` under `text-anchor="end"` at
x=400 puts its rect at 265.188, 80 left of the unspaced 345.188, and under
`middle` at x=200 at 132.594, 40 left. A `<tspan>` inherits the property, and
`AB<tspan>CD</tspan>` measures 272.844, the same as `ABCD` in one run, so the
trailing gap of `B` is what carries the pen to `C`. SVG 2's text layout model is
CSS text layout; the canvas drawing model is not.

What stays open is written in the task of the row this phase came from: a
non-zero `letter-spacing` disables common ligatures in CSS Text 3 §3.1 and the
shaper still applies whatever `font-variant-ligatures` asks, and the terminal
renderer's one-character-per-cell grid cannot move a character for the spacing of
the one before it. A third door is written down as its own task: SVG
presentation properties are read from attributes and the `style` attribute only,
so a `<style>` rule for `letter-spacing`, `font-size` or `fill` never reaches an
SVG element at all (`docs/tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md`).
