# Phase 1487: `font-feature-settings` asks the font for its caps

Row: [`ROADMAP.md`](../../ROADMAP.md) Tier 1 row 1's `font-variant-caps` clause.
Finding:
[1487](../findings/1487-the-low-level-door-asked-for-nothing.md). Task:
[`docs/tasks/1349-small-caps-a-font-does-not-have.md`](../tasks/1349-small-caps-a-font-does-not-have.md),
the `font-feature-settings`' raw tags bullet.

## What was wrong

Phase 1349 made `font-variant-caps` ask a face for `smcp`/`c2sc`/`pcap`/`c2pc`/
`unic`/`titl` and Phase 1395 synthesised them where the face has none. The
six features have a second door — CSS Fonts 4 §6.5's `font-feature-settings` —
and it opened onto nothing. The declaration was parsed by
`parse_font_feature_ligatures`, a function whose own name says which four tags
it knows: `liga`/`clig`, `calt`, `dlig`, `hlig`. A `"smcp"` pair walked the list,
found no bit to set, and was dropped on the floor with no error and no effect.

On Phase 1349's fixture at 20px, before and after:

| the page writes | Chromium 158 | Litebird before | Litebird after |
| :--- | ---: | ---: | ---: |
| `font-feature-settings: "smcp" 1` (`abf`) | 36 | **60** | 36 |
| `font-feature-settings: "c2sc" 1` (`AB`) | 24.813 | **40** | 24.8 |
| `font-variant-caps: small-caps` | 36 | 36 | 36 |
| `small-caps` + `"smcp" 0` | 60 | **36** | 60 |
| `"smcp" 1000` (`abf`) | 36 | **60** | 36 |
| `"smcp" 1,"c2sc" 1` (`aA`) | 24.406 | **40** | 24.4 |
| `"smcp" 1,"smcp" 0` (`abf`) | 60 | **60** | 60 |
| `font-feature-settings: "kern" 1` (`abf`) | 60 | 60 | 60 |

The remainder between the last two columns is Chromium's `LayoutUnit`, 1/64 of
a pixel per glyph, exactly as in Phase 1395. The `kern` row is there because it
is the row that must *not* move: this engine reads no `kern` tag and the
declaration is a declaration of nothing either way, and the check says so rather
than leaving a tag that does nothing untested.

## What changed

- `include/litebird/css/StyleResolver.hpp` — `font_feature_caps_enable` /
  `font_feature_caps_disable`, the caps lane's pair of bytes beside the ligature
  pair, and `caps_flags()` composing them over the property:
  `(caps_features_of_property() | enable) & ~disable`. The property's own switch
  keeps its body and becomes `caps_features_of_property()`, because it is no
  longer the whole answer. §6.5 applies the low-level declaration after the
  high-level properties, so a disabled tag beats `font-variant-caps` — the row
  above where `small-caps` with `"smcp" 0` is 60 — and an enabled one fills in a
  feature the property did not name.
- `src/css/StyleResolver.cpp` — `parse_font_feature_settings`, the same walk of
  the `"tag" on/off` list with four outputs instead of two: the four ligature
  tags keep their bits and the six caps tags get theirs, and a tag that is in
  neither lane still changes nothing and is still not an error. The longhand's
  `inherit`/`initial`/`normal` branch sets and clears the new pair with the old
  one.
- The four copies the ligature pair has, which the caps pair needs for the same
  reason (a child measured under one style and drawn under another): the text
  box's style copy, the parent-inheritance copy, and the `all:` snapshot and
  restore. `MeasureKey` needed nothing — it already carries the composed
  `caps` bits, so two runs that differ only in a tag are different widths in the
  measurement cache.

## What it was measured with

- `tests/suites/1487-font-feature-settings-asks-the-font-for-its-caps.cpp`, 90
  checks, in five sections: the six tags through `TrueTypeFont::shape_glyphs`
  on the fixture (60 → 36, 40 → 24.8, and so on) so the shaper's side is known
  before the cascade is asked; the same six through a **page** — the
  declaration, the parser, the cascade, `caps_flags()`, layout and the registry
  — with the malformed values (`smcp 1` unquoted, `"smcp" -1`, a three-letter
  `"smc"`) dropped and the accepted ones (`on`, `off`, `0`, `1`, `1000`) right;
  the two doors composing, including the `all-small-caps` row where only `smcp`
  was disabled and the capitals are still substituted (24.8) while the lowercase
  is not (40); inheritance and the four copies (`inherit`, `initial`, `normal`,
  `unset`, `all: unset`); and one page with two rows, `abf` and `abf` under
  `"smcp" 1`, which must measure 60 and 36 in one pass and carry
  `kCapsNone`/`kCapsSmallCaps` into the painted command, the ink ending 14
  columns further left on the asked row.
- The numbers are read off Chromium 158 through
  `tools/reference/reference_boxes.cjs` (the harness the layout differential
  uses) on the same fixture, and every one of them is written beside its check:
  36, 24.813, 60, 36, 60, 24.406, 23.609. `24.8` against `24.8125` and `24.4`
  against `24.40625` are the same value and the browser's snapping, so the
  suite asserts both and says which is which.
- `make test`: **1281 of 1281 suites pass**, this one among them, with the
  registry put back as it was found. `make diff-computed` (2,646 answers, 0
  disagreements), `make render-conformance` (95/95 and 41/41, `toDataURL`
  45,016/45,016) and the document checks are unchanged: no computed value moved
  and no page in the pixel corpus writes `font-feature-settings`.

## What is still open

- **`font-variant`'s other components** — `historical-forms`, `lining-nums`,
  `oldstyle-nums`, `slashed-zero`, the east-asian and alternates groups — are
  still accepted by the shorthand and dropped. They are the same kind of bit on
  the same channel (`hist`, `lnum`, `onum`, `zero`, `fwid`, `hwid`, …) and each
  wants its own lane, its own fixture and its own oracle.
- **The Canvas side has the features and not the synthesis** (Phase 1392,
  Phase 1395): `ctx.fontVariantCaps` reaches the shaper's caps bits, and
  `CanvasRenderingContext2D` has no `fontFeatureSettings` attribute in the
  standard at all, so `"smcp" 1` written on a page's canvas is not a thing this
  phase can be measured on.
- **A face with some of the six** — Phase 1395's open question — is unchanged
  here: the plan is per feature, and no fixture has `smcp` without `c2sc`.
