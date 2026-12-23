# Phase 1329: an oblique names its own angle

`ROADMAP.md` Tier 1 row 1 — *Font fallback, `font-family` selection,
`@font-face`, `font-style`, `font-weight`, `kern`* — its "Still open" clause
"no `oblique <angle>` (a fixed 14° synthetic slant is applied)",
[finding 1329](../findings/1329-the-oblique-angle-was-a-keyword.md).

## What was wrong

`font-style` was three keywords and nothing more. `oblique 10deg` failed the
grammar, so the declaration never reached the cascade; the computed style had a
`FontStyle` with no angle in it; and `FontRenderer` sheared every synthesised
oblique by a constant, so every slant on every page was the same slant:

```
font-style: oblique 10deg    here "normal"        Chromium 158 "oblique 10deg"
font-style: oblique 90deg    here "normal"                     "oblique 90deg"
font-style: oblique 0.5rad   here "normal"                     "oblique 28.5deg"
font-style: oblique 45deg    here upright glyphs               sheared by tan(45deg)
```

The last line is the one a page could see: a 100px `H` at `oblique 45deg` leaned
exactly as far as a bare `oblique` — a quarter of its height — because there was
one shear in the engine and no way for a page to name another.

## The measurements

Read whole in Chromium 158.0.0 through `tools/watch/chrome.sh` before any code
was written, on `tests/computed/1329-oblique-angle.html` (71 readings). What it
answers is two rules, neither quite the standard's:

- **The bound is on the number as written, whatever its unit.** CSS Fonts 4 §2.3
  says the angle is in `[-90deg, 90deg]`; Chromium 158 checks that the written
  number is in `[-90, 90]` *in its own unit* before converting: `oblique 91deg`,
  `oblique 95grad` and `oblique 90.5grad` are refused, while `oblique 1turn` and
  even `oblique 1.1turn` (396deg) are declarations that clamp to 90deg.
- **The computed value is degrees on a quarter-degree grid, truncated.** Degrees,
  clamped to ±90, then `trunc(deg * 4) / 4`; a grid value of 0 is `normal`.
  `0.6rad` → `34.25deg`, `90grad` → `81deg`, `1rad` → `57.25deg`,
  `0.24deg` and `-0.1deg` → `normal`, `1turn` and `1.1turn` → `90deg`.

| spelling | Chromium 158 computes |
| :--- | :--- |
| `oblique` | `oblique` (no angle: the 14° default, not stated) |
| `oblique 10deg`, `OBLIQUE 10DEG` | `oblique 10deg` |
| `oblique 0deg`, `oblique 0.24deg`, `oblique -0.1deg` | `normal` |
| `oblique 90deg`, `oblique -90deg` | `oblique 90deg`, `oblique -90deg` |
| `oblique 0.5rad`, `oblique -0.25rad` | `oblique 28.5deg`, `oblique -14.25deg` |
| `oblique 33.3deg`, `oblique -12.34deg` | `oblique 33.25deg`, `oblique -12.25deg` |
| `oblique 50grad`, `oblique 0.25turn`, `oblique 1turn`, `oblique 1.1turn` | `oblique 45deg`, `oblique 90deg`, `oblique 90deg`, `oblique 90deg` |
| `oblique 91deg`, `oblique 95grad`, `oblique 90.5grad`, `oblique 10`, `oblique 10px`, `oblique 10%`, `oblique 10deg 20deg` | refused — no value |

Inheritance and the shorthand follow the property: a `<span>` in an
`oblique 30deg` paragraph leans 30deg and `getComputedStyle` says so; `font:
oblique 10deg 20px serif` sets the longhand; `font: 20px serif` after an
`oblique 45deg` resets it to `normal`. Canvas 2D is the exception and stays as
it was: `font = "oblique 10deg 16px serif"` drops the angle — that is what
Chromium does too.

## What changed

1. **`include/litebird/css/CssText.hpp`** — `CssAngle`, `css_angle_parse`
   (`deg`/`grad`/`rad`/`turn`, case-insensitive, no unitless), and the two
   readers the grammar and the cascade share:
   `css_oblique_font_style` (is this a value of the property, by the *written*
   bound) and `css_oblique_angle_degrees` (its angle in degrees), plus
   `css_number_text` (`%.6g`), which is how a written unit survives back into
   the inline style.
2. **`src/css/CssParser.cpp`** — the `font-style` entry of the keyword table is
   the one property a value of which can be two words, so it is asked of the
   angle parser instead of the table.
3. **`include/litebird/css/StyleResolver.hpp`, `src/css/StyleResolver.cpp`** —
   `ComputedStyle::font_style_oblique_stated` and `font_style_oblique_deg` (the
   quarter-gridded computed value), `oblique_skew()` (0 for `normal`,
   `kSyntheticObliqueSkew` for a bare `oblique`/`italic`, else
   `tan(deg)`), inheritance of both fields with the keyword, the `font`
   shorthand's angle token and its reset, and both fields in `hash_key` so two
   boxes that lean differently cannot intern one style.
4. **`src/js/DomStyleBindings.cpp`** — `font-style`'s computed and specified
   serialisation (`oblique 10deg`, `oblique 28.5deg`, `%.6g` numbers, lowercase
   unit, `oblique 0deg` → `normal`), the UA defaults, and the attribute path.
5. **`include/litebird/render/PaintCommand.hpp`, `FontRenderer.hpp`,
   `FontRenderer.cpp`, `PaintCommand.cpp`, `BitmapRenderer.cpp`** — the skew
   rides from the style to the text box, to the `DrawText` command, into the
   sheared glyph cache (whose key now includes the skew), and to the paint.

## What is left

- **`@font-face { font-style: oblique 10deg }`** is still read as a keyword by
  the descriptor grammar, so a face's own angle does not reach face selection.
  Chromium keeps it and echoes `"oblique 10deg"`. Recorded in
  [`docs/tasks/1329-a-font-face-oblique-descriptor-names-no-angle.md`](../tasks/1329-a-font-face-oblique-descriptor-names-no-angle.md).
- **`italic <angle>`** (the draft's second way to name a slant) is not a value
  here and is not one in Chromium 158 either.
- The unstaged shear is **0.25**, not `tan(14deg)` = 0.2493: that is the
  constant every synthesised oblique was drawn by before this phase, kept so a
  page that names no angle is pixel-identical to `main`. The finding records it.

## Checks

- `make -j2 build/test_suite` and `./build/test_suite` — **green**, the new
  suite included (`tests/suites/1329-font-style-oblique-angle.cpp`, one
  `TEST(font_style_oblique_angle_names_its_own_slant)`: grammar, computed
  values, inheritance, the shorthand's reset, and the painted lean read off the
  bitmap).
- `make asan-suite SUITE=tests/suites/1329-font-style-oblique-angle.cpp` —
  one suite passed, clean under ASan+UBSan. (The sandbox needs `-j1` here:
  `-j2` was OOM-killed compiling `src/js/DomHtmlBindings.cpp`.)
- The suite's painted-lean block took three tries against the runner, and the
  three are worth recording because the last one is the check that should have
  been written first. It began by asking the bitmap for a fixed fraction of the
  run's height (0.24–0.26) and the Ubuntu runner failed it; then for
  `skew * rows` within a pixel and a bit, and the runner failed that too — its
  face puts that lean a pixel or two from this sandbox's, and an ink edge is
  where anti-aliasing says it is. What it asks now is the engine's and the
  same everywhere: what skew the `DrawText` command carries (exact), and then
  whether two shears on the same glyph move its ink in the ratio of the
  shears — `45deg` four times a bare `oblique`, `10deg` `tan(10deg)/0.25` of
  it — which no face and no rasteriser can change.
- `make diff-computed` — 2,646 graded answers, **0 disagreements**;
  `make diff-style-api` — 4,340, **0**; `make diff-declarations` — 5,930, **0**.
- The oracle page against Chromium 158.0.0: 71 readings, **0 disagreements**;
  **23 of them differed on `main` `9b08662`**.
- Painted ink, measured per row on the rendered PNG (100px `sans-serif` `H`,
  73 rows of ink): bare `oblique` and `italic` shift **18px** (0.25), `oblique
  10deg` **13px**, `oblique 45deg` **72px**.
