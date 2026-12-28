# Phase 1395: small caps a font does not have are synthesized

Row: [`ROADMAP.md`](../../ROADMAP.md) Tier 1 row 1 — Phase 1349's clause ended
"while the browser's synthesis for a font that has none is filed as a task".
Finding: [1395](../findings/1395-the-caps-a-browser-draws-itself.md). Task:
[`docs/tasks/1349-small-caps-a-font-does-not-have.md`](../tasks/1349-small-caps-a-font-does-not-have.md),
whose first bullet this phase takes.

## What was wrong

Phase 1349 made `font-variant-caps` reach the font: the six keywords became
`GSUB` bits, they rode the cascade through layout and paint, and the face was
asked for `smcp`/`c2sc`/`pcap`/`c2pc`/`unic`/`titl`. What it did when the face
said no was nothing. A page that asked a face without `smcp` for small capitals
got the lowercase glyphs at full size — the same page with the declaration
ignored.

A browser does not do that. Chromium 158 builds the small capitals itself, and
this phase draws them the way it does. That the rule has to be *measured* is the
whole difficulty: CSS Fonts 4 §6.2 names the features and says nothing at all
about the face that has none, so the reference is not the text of the standard
but the engine a page is actually read in.

On the fixture below at 20px, before and after:

| the page asks for | Chromium 158 | Litebird before | Litebird after |
| :--- | ---: | ---: | ---: |
| `small-caps` (`abf`) | 37.813 | **24** | 37.8 |
| `all-small-caps` (`ABF`) | 37.813 | **54** | 37.8 |
| `petite-caps` (`abf`) | 37.813 | **24** | 37.8 |
| `all-petite-caps` (`ABF`) | 37.813 | **54** | 37.8 |
| `unicase` (`aA1-`) | 33.906 | **45** | 33.9 |
| `titling-caps` (`ABF`) | 54 | 54 | 54 |

The remainder between the two right-hand columns is not a disagreement: Chromium
lays text out in `LayoutUnit`, 1/64 of a pixel, and this engine in floats, so a
run of *n* glyphs may differ by *n*/64. Every case above is inside that.

## The rule, as the reference gave it

Read off Chromium 158 by drawing the same page in
`tools/reference/reference_boxes.cjs` and reading the content-box width of each
span:

- **A synthesised capital is the uppercase glyph of the character at
  `round(0.7 × font-size)` whole pixels**, and it carries that glyph's advance
  at that size. Not the lowercase glyph drawn narrow: on a face whose `a` is
  400 units and `A` 1000, `abf` under `small-caps` is 37.8px, which is the three
  capitals at 14px — the lowercase ones shrunk would be 15.1px.
- **The size is a whole number of pixels**, which is visible as soon as the font
  size is not a multiple of ten: at 21px the capitals are drawn at 15px (not
  14.7) and the run is 40.5px where Chromium reports 40.516; at 40px they are
  28px and the run is 75.6 against 75.609.
- **`small-caps` and `petite-caps` do exactly the same thing** on a face that
  has neither `smcp` nor `pcap`: 37.813 either way. Chromium does not use a
  smaller factor for petite.
- **`small-caps` leaves capitals alone** — `ABF` measures 54 with the
  declaration and without it — while an **`all-` value scales every other
  character too**: capitals, digits, punctuation, and the space itself (`a b`
  under `all-small-caps` is 32.203, the space at 7px).
- **`unicase` scales everything *but* the lowercase**: `aA1-` is 33.906, the
  capital at 14px and the digits and hyphen at 7/10, the `a` untouched at 8px.
  Chromium does not turn the capital into its lowercase glyph, so this does not
  either.
- **`titling-caps` is never synthesised.** `ABF` is 54 either way.

Where a face has *some* of the six, the plan is per feature: a missing `smcp`
syntheses the lowercase, a missing `c2sc` scales the rest under an `all-` value,
a present one is left to the face (a face with the real `smcp` glyphs keeps
them — the fixture from Phase 1349 still measures 36px on `abf`, not 37.8, and
nothing in its shaped run carries a synthesised size).

## What changed

- `TrueTypeFont::caps_feature_mask()` — which of the six this face's `GSUB`
  actually applies, as `CapsFlags` bits. Read from the **lookups**, not from the
  feature records: a `smcp` feature with an empty lookup list substitutes
  nothing, and a browser synthesises for that face too.
- `src/render/FontRenderer.cpp` — `caps_synthesis_plan()`, `synthetic_caps_px()`
  (`lround(0.7 × size)`, clamped) and `simple_upper_codepoint()` (the Unicode
  simple uppercase mapping, from the tables the string builtins already carry;
  a character whose mapping expands to several — `ß` → `SS` — is left where it
  was, because that is not one glyph). In `shape_text`, a glyph of a face
  missing the feature is replaced by its uppercase glyph and its advance
  recomputed at the synthesised size; `titling-caps` never enters the plan.
- `ShapedGlyph::synth_px` — the pixel size this glyph is rasterized at when it
  is not the run's own. `draw_text` reads it per glyph, so the ink is drawn at
  the size the advance was computed at; the run's other glyphs keep the run's
  size. Measurement needed nothing: `measure_text` sums `ShapedGlyph::advance`,
  which is now the synthesised advance.
- `tests/font/1395-nocaps.ttf` and its generator — see below.
- `tools/shaping/caps_synthesis.py` and `make verify-caps-synthesis` — the
  oracle: the model against the reference engine, 19 cases, with three controls
  that a wrong model is caught.

## What it was measured with

- `tests/font/1395-make-nocaps-fixture.py` builds `tests/font/1395-nocaps.ttf`
  from `tests/wpt/fonts/Ahem.ttf` with fontTools: **no `GSUB` at all**, which is
  the case the phase is about, and an advance per glyph so that which glyph was
  drawn and at what size are numbers rather than an inspection of pixels:

  | | | | |
  | :--- | ---: | :--- | ---: |
  | `a` | 400 | `A` | 1000 |
  | `b` | 300 | `B` | 800 |
  | `f` | 500 | `F` | 900 |
  | `c` | 350 | `C` | 850 |
  | `d` | 320 | `D` | 820 |
  | `1` | 600 | `2` | 620 |
  | `-` | 250 | space | 500 |

  The generator re-reads what it wrote and records the family, the hashes, the
  advances and the absence of `GSUB` in `tests/font/1395-nocaps-manifest.json`.
- `tests/suites/1395-small-caps-a-font-does-not-have-are-synthesized.cpp`, 82
  checks: that the fixture really has no `GSUB` and reports no caps feature,
  while the Phase 1349 face reports all six; the widths of all six values on
  `abf`/`ABF`/`aA1-`/`a b`, each asserted against the value the model gives
  *and* against Chromium's, inside its 1/64; the two sizes that show the
  rounding (21px and 40px); the shaped run's glyph ids, `synth_px` and advances
  (the lowercase becomes the uppercase glyph at 14px, a capital under
  `small-caps` keeps both of its own, `unicase` scales the capital and not the
  letter); the Phase 1349 face left unsynthesised; the painted ink (20 columns
  and rows for the glyph as it is, 14 and 15 for the synthetic capital — the
  square is one em at the size drawn); and a page whose cascade carries the
  value through layout into `DisplayList` and `BitmapRenderer`.
- `make verify-caps-synthesis` (`tools/shaping/caps_synthesis.py`) — the
  independent oracle. It writes a page holding all 19 cases, copies the fixture
  beside it and runs Chromium 158 through the same `reference_boxes.cjs` the
  layout differential uses, then compares the browser's width with the rule's
  arithmetic: **19 cases, 0 disagreements**. `--self-test` is the model against
  the numbers Chromium gave on the day it was measured — no browser needed — and
  holds three controls: a model that drew at 0.8em, one that kept the lowercase
  glyph, and one that scaled a capital under plain `small-caps` must each be
  refused. All three are.
- `make test`: **1219 of 1219 suites pass**, this one among them. The registry
  is put back the way the suite found it (`RestoreFonts`, as Phase 1325 and 1349
  do), because a family left behind changes the family indices
  `font_family_selects_a_face` counts.
- `make render-conformance` (90/90 and 41/41, `toDataURL` 45,016 of 45,016),
  `make diff-computed` (200 cases, 2,646 answers, 0 disagreements) and the four
  document checks are unchanged: no page in the pixel corpus uses
  `font-variant-caps`, and no computed value moved.

## What is still open

- **Canvas `ctx.fontVariantCaps`** still selects no face: `Canvas2D` shapes
  without the caps flags, so the DOM and the canvas answer differently for the
  same font and the same value.
- **`font-feature-settings`' raw tags.** `"smcp" 1` is a legal way to ask for
  the same feature and `parse_font_feature_ligatures` still reads only
  `liga`/`clig`.
- **`font-variant`'s other components** — `historical-forms`, `lining-nums`,
  `oldstyle-nums`, `slashed-zero`, the east-asian and alternates groups — are
  accepted by the shorthand and dropped.
- **A face with some of the six** is planned per feature here, but only the
  all-and-nothing faces are graded: no fixture has, say, `smcp` without `c2sc`,
  so what Chromium does with the digits under `all-small-caps` on such a face is
  a guess this phase records and does not claim.

The three remaining bullets of the task are unchanged and still
[its own](../tasks/1349-small-caps-a-font-does-not-have.md).
