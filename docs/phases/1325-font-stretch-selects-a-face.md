# Phase 1325: `font-stretch` chooses a face

Row: [`ROADMAP.md`](../../ROADMAP.md) Tier 1 row 1, whose **Still open** clause
said "no CSS `font-stretch` face selection (Canvas 2D's `fontStretch` now uses
`OS/2.usWidthClass` for width-aware matching since Phase 902; the CSS
cascade/layout path still asks for normal width)". Finding:
[1325](../findings/1325-the-computed-value-nobody-asked-the-font-for.md).

## What was wrong

Two halves of one property, both missing, and each one made the other invisible.

**The cascade kept `font-stretch` and nothing read it.** It was on the list of
known properties, it inherited, the `font` shorthand reset it, and
`getComputedStyle(el).fontStretch` answered `75%` for `condensed` before this
phase — the script-facing computed value has been right for a long time. What
was missing was every consumer: `apply_declaration` had a branch for
`font-kerning`, `font-feature-settings`, `font-family` and the rest of the font
group and none for `font-stretch`, so the declaration was parsed, dropped, and
`ComputedStyle` had no field to hold it. Layout then handed the font layer a
literal `5` — the normal width class — at all seven places it measures or
positions text, which is why the property changed nothing a page could see.

**A `@font-face` rule's `font-stretch` descriptor was dropped the same way.**
`parse_font_face` read `font-family`, `src`, `font-weight`, `font-style` and
`unicode-range`, and every other descriptor fell through the `if`-chain. So
every webfont was registered at width class 5 — `FaceEntry`'s own comment said
so: *"webfonts use the CSS descriptor default (normal) until that descriptor is
modeled"*. A family served as three files (condensed, normal, expanded) was
three faces of identical width class, and a page asking for the condensed one
got whichever file `pick_face` reached last.

Measured on the probe page below, on the tree before this phase:

| the page asks for | Chromium 158.0.0 | Litebird before | Litebird after |
| :--- | ---: | ---: | ---: |
| `font-stretch: condensed` (`#c`) | 52 px | **68 px** | 52 px |
| `font-stretch: normal` (`#n`) | 60 px | **68 px** | 60 px |
| `font-stretch: expanded` (`#e`) | 68 px | 68 px | 68 px |

Three of three were drawn in the expanded face. The third number was right by
accident — the expanded file was the one registered last — which is exactly the
kind of agreement a differential against one page would take for health.

The reproduction needs a family with two widths, and this host has none: the
five faces installed here (`DejaVu Sans`, its bold, `Mono`, `Mono Bold`,
`Serif`, `Serif Bold`) are all `OS/2.usWidthClass` 5. So the three faces are
patched out of `tests/font/661-first.ttf` — `usWidthClass` 3/5/7 and one advance
for every glyph, 1300/1500/1700 units, so at 20 px two `X`s come to 52/60/68 px
and a wrong face cannot coincidentally match. That is the same byte surgery
Phase 902's canvas suite does, and the fixture stays fontTools-free.

## What changed

- `include/litebird/css/StyleSheet.hpp` — `FontFaceRule` carries the
  descriptor as `width_min`/`width_max`, rungs 1..9, both ends inclusive.
- `src/css/CssParser.cpp` — `parse_font_face_stretch`: the nine keywords, a
  percentage, or a range of two, which is CSS Fonts 4 §2.4's grammar for the
  descriptor — `<percentage [0,∞]>`, so `30%` and `300%` are values and only a
  negative percentage is not. The nearest rung stands for a value between
  rungs (`30%` is rung 1, `300%` is rung 9), and an unreadable value leaves the
  descriptor's initial `normal`, the way `font-weight`'s parser already treats
  one.
- `src/css/DocumentStyles.cpp` — the range reaches `register_webfont`.
- `include/litebird/render/FontRenderer.hpp`, `src/render/FontRenderer.cpp` —
  `FaceEntry::width_class` becomes `width_min_class`/`width_max_class`
  (`describe()` reads the same rung twice from `OS/2` for a static face), and
  `pick_face`'s `width_rank` ranks the *interval* a face covers rather than a
  point: a requested class inside it is distance 0, outside it the nearer end
  stands. For a point face that is the old rule exactly — CSS Fonts 4 §5.2's
  directional search, narrower first at or below normal, wider first above.
- `include/litebird/css/StyleResolver.hpp` — `ComputedStyle::font_stretch`,
  the percentage the standard makes the computed value, and
  `font_width_class()`, which snaps it to the nearest rung (a tie below 100%
  goes narrower, above 100% wider, the direction §5.2 searches). Part of the
  style hash and of `ComputedStylePool::inherited_only`, without which two
  boxes that differ only in width would share a cached style and one of them
  would be measured in the other's face.
- `src/css/StyleResolver.cpp` — the parse branch (keywords, any non-negative
  percentage, `inherit`/`unset`/`initial`, a negative percentage dropped),
  inherited from the parent, restored by `all: unset` beside the other font
  longhands, and the
  `font` shorthand sets `font-stretch` when it names a width keyword
  (`font: condensed 12px serif`) and resets it to `normal` when it does not.
- `src/layout/LayoutBox.cpp`, `src/layout/FloatTableLayout.cpp`,
  `src/render/PaintCommand.cpp`, `src/render/BitmapRenderer.cpp` — the width
  class reaches every measure and every paint: `measure_text`, `draw_text`,
  `em_ascent_descent`, `css_baseline_offset`, and `effective_line_height`'s
  `normal_line_height` (line metrics come from the face that was chosen).
  `DrawTextCommand` carries it, so a painter cannot pick a different face than
  layout measured — the same argument finding 84 made for kerning.

Two of this phase's own bugs are worth the line, because the suite caught both
before the branch was pushed. The `font` shorthand's reset was emitted *after*
the width keyword it had just read, so `font: condensed 12px serif` came out
normal (only the second of the two mechanisms was tested by the first draft's
assertion, which is what made it visible). And the tie rule was wrong on paper:
68.75% is exactly halfway between 62.5% and 75% and belongs to the narrower
rung, which the code did and the first expectation did not.

## What it was measured with

- `tests/suites/1325-font-stretch-selects-the-face-the-page-asked-for.cpp`,
  116 checks over the three patched faces:
  - the descriptor reaches the registry: `Row1325` is `{3,3},{5,5},{7,7}`,
    `font-stretch: 50% 200%` is one face of `{1,9}`, `75%` is `{3,3}`, `30%` is
    `{1,1}` and `300%` is `{9,9}` (the grammar is `<percentage [0,∞]>`), and a
    negative percentage or `sideways` is `{5,5}` (the descriptor's initial
    value);
  - layout asks for it: `condensed`/`normal`/`expanded` measure 52/60/68, and
    a request no face covers takes the nearest rung in the standard's direction
    (`ultra-expanded` → 7, `ultra-condensed` → 3);
  - the display list carries class 3 and 5, and `BitmapRenderer` paints the two
    runs four columns apart (right edge 45 against 49);
  - a **host** face is asked for its own `OS/2.usWidthClass` — the same three
    files registered as files rather than as webfonts, `ListFirst661` at
    52/60/68, `semi-condensed` (class 4, no face) taking class 3 and
    `ultra-expanded` class 7;
  - the cascade's own semantics: inheritance, `68.75%` → rung 2, `118.75%` →
    rung 7, `-10%` dropped in favour of the inherited value, `0%` → 1,
    `30%` → 1, `50%` → 1, `200%` → 9, `300%` → 9,
    `font: condensed 20px serif` → 3 with family `serif`, `font` alone → 5,
    `all: unset` → inherited, `initial` → 5, and `getComputedStyle` answering
    `68.75%`, `75%`, `300%` for the same elements and the inherited `75%` where
    a negative percentage was dropped.
- The same page in **Chromium 158.0.0** — the build
  `tools/reference/diff_reference.py` pins — through the reference harness'
  own `@sparticuz/chromium` package: `getComputedStyle` `75%`/`100%`/`125%` and
  text rects 52/60/68, agreeing with the engine after the change and disagreeing
  on two of three before it.
- `make test`: **1160 of 1160 suites pass**, the new one among them. Nothing
  else on the board moved: no WPT or test262 score is touched by a font-matching
  change, and `make render-conformance`'s corpus is font-independent by design
  (it draws with the fallback bitmap face).

## What the trial sent back

The first watch's trial (Virel, Chromium 158.0.8127.0) sent this phase back
with **LOST 1** and a descriptor bug, both the same mistake: the phase read
CSS Fonts 4's *keyword* ladder as the property's grammar. §2.4's grammar for
both the property and the descriptor is `<percentage [0,∞]>` — a *continuous*
axis, from `0%` upward with no upper end — and the nine keywords are nine
points on it, not its edges.

| the page asks for | Chromium 158.0.8127.0 | before the mend | after |
| :--- | ---: | ---: | ---: |
| `font-stretch: 300%` (host faces 3/5/7) | 68, computed `300%` | 60 (dropped) | 68 |
| `font-stretch: 30%` | 52, computed `30%` | 60 (dropped) | 52 |
| `font-stretch: 0%` | 52, computed `0%` | 60 (dropped) | 52 |
| `@font-face { font-stretch: 30% }` | registers a narrow face | collapsed to `normal` | rung 1 |
| `@font-face { font-stretch: 300% }` | registers a wide face | collapsed to `normal` | rung 9 |

Fixed by accepting any finite non-negative percentage in
`StyleResolver.cpp` and `CssParser.cpp` (a value below the ladder is rung 1,
above it rung 9; only a *negative* percentage is outside the grammar), by
using `-10%` for the suite's invalid-grammar case, and by adding the
`<percentage [0,∞]>` cases to both halves of the suite. The descriptor page the
trial used — one family, three files, descriptors `30% / 100% / 300%`, elements
asking for `30%`, `0%`, `45%`, `100%` and `300%` — now agrees with Chromium 158
on all five rows: **52 / 52 / 52 / 60 / 68**, computed `30% / 0% / 45% / 100% /
300%` on both sides.

The mend also turned up a second consumer that had to be told the same grammar:
`getComputedStyle(el).fontStretch` answered `-10%` and `sideways` back
verbatim, because `src/js/DomStyleBindings.cpp` echoes a declaration it does
not understand for every property. Chromium inherits there (`75%` inside a
`condensed` parent), and the layout cascade now drops the value, so the reader
and the font would have disagreed about the same element. The reader validates
`font-stretch` against §2.4 and hands an invalid value to the inheritance walk
it already has; `getComputedStyle` now answers `75%`/`300%`/`75%` for
`-10%`/`300%`/`sideways` inside a `condensed` parent, which is what Chromium
158 answers.

## Correction after this phase

The first task note after Phase 1325 misidentified six `Selection.modify`
line-caret measurements as Range rectangle metrics. They are in
`sel_modify::Ctx::caret_x` and `line_points`; Phase 1346 passes each fragment's
font-width class through them. The Range getters are stubs and do not measure
text, so their implementation is a separate open task:
[`Range rectangles`](../tasks/1346-range-rectangles-return-empty-geometry.md).

## What is still open

- **No variable-font instancing.** A face whose rule says
  `font-stretch: 50% 200%` is now eligible for every width, and what is drawn
  is the file's default instance: there is no `avar`/`HVAR`, no user-space
  coordinate and no interpolation, which is the roadmap's CFF2-instancing row
  and not this one.
- **Range rectangles remain unimplemented**: `Range.getClientRects()` is a
  stub returning `[]`, and `getBoundingClientRect()` returns an empty rect.
  Neither method measures text. See the open
  [`Range rectangle task`](../tasks/1346-range-rectangles-return-empty-geometry.md).
- `font-stretch` percentages between rungs still collapse to a rung for
  matching (`63%` and `62.5%` select the same face), which is only visible with
  a font that has a continuous axis — the same instancing gap.
- No `oblique <angle>`, no small caps, no `font-variant-ligatures` shorthand:
  unchanged by this phase.
