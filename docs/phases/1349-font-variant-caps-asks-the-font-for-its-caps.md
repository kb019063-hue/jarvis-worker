# Phase 1349: `font-variant-caps` asks the font for its caps

Row: [`ROADMAP.md`](../../ROADMAP.md) Tier 1 row 1, whose **Still open** clause
said "no small caps". Finding:
[1349](../findings/1349-the-property-that-asked-the-font-for-nothing.md).

## What was wrong

`font-variant-caps` was a property the engine knew by name and never asked a
font about.

It was on the object model's list of properties, and `getComputedStyle` echoed
back whatever a page wrote -- `small-caps` for a `<div style="font-variant-caps:
small-caps">`, and `normal` for the words that are not values of it. The
`font-variant` shorthand already accepted all six caps keywords and threw them
away (`continue` in its token loop), and the `font` shorthand reset a property
that had no field to reset. There was no `apply_longhand` branch, no
`ComputedStyle` member, and no place in the shaper where a caps feature could
have been asked for: the `GSUB` plan builder gave a feature tag a bit only for
the eight it knew -- `ccmp`, `locl`, `rlig`, `rclt`, `liga`, `clig`, `calt`,
`dlig`, `hlig`, the Hangul and Arabic joining ones -- and a lookup reached by
`smcp` got `kGsubFeatNone`, which is never selected.

So a page that asked for small caps got its text, glyph for glyph, exactly as
it would have without the declaration. Measured at 20px on the fixture below,
on the tree before this phase and after it:

| the page asks for | Litebird before | Litebird after |
| :--- | ---: | ---: |
| `font-variant-caps: normal` (`abfAB`) | 100 px | 100 px |
| `font-variant-caps: small-caps` | **100 px** | 76 px |
| `font-variant-caps: all-small-caps` | **100 px** | 60.8 px |
| `font-variant-caps: petite-caps` (`cdCD`) | **80 px** | 60.8 px |
| `font-variant-caps: all-petite-caps` (`cdCD`) | **80 px** | 42.4 px |

The before column is one number repeated because the declaration changed
nothing at all: not the glyphs, not the advances, not the ink.

## What changed

- `include/litebird/css/StyleResolver.hpp` — `FontVariantCaps`, the six values
  as the specified keyword (one value, not a set, so `getComputedStyle` and the
  shorthands answer the word the author wrote), `ComputedStyle::caps_flags()`,
  which is CSS Fonts 4 §6.2's table as a bitmask, and
  `font_variant_caps_name()` for the reader and the shorthands. The bits are
  mirrored by `TrueTypeFont::CapsFlags`, as `FontVariantLigatures` is by
  `LigatureFlags`.
- `src/css/StyleResolver.cpp` — `parse_font_variant_caps`, the `apply_longhand`
  branch (inherit, `initial`, the keyword, anything else dropped so the
  inherited value stands), the property in `all_longhands()` and in the
  inherited set `all: unset`/`revert-layer` reads, the `all` snapshot the loop
  restores, the style hash, and the copy a text or anonymous box is measured
  with. The `font` shorthand resets it to `normal` (§6.1: the shorthand resets
  every font property it does not name) in all three of its paths, and
  `font-variant` now emits the caps component it used to skip -- or resets it
  for `normal`/`none` -- while refusing a second caps keyword.
- `src/css/CssParser.cpp` — the value grammar, so `lining-nums` or `banana` is
  no declaration of this property rather than a string the reader echoes.
- `include/litebird/render/FontRenderer.hpp`, `src/render/FontRenderer.cpp` —
  six `GsubFeatureMask` bits (`smcp`, `c2sc`, `pcap`, `c2pc`, `unic`, `titl`),
  the tag-to-bit mapping in the `GSUB` plan builder, and the six bits ORed into
  the per-run feature mask where the ligature bits already were. Caps are
  asked of the face the run is drawn in, per glyph, exactly as `liga` is --
  including inside an Arabic run, where the per-glyph masks are computed by the
  joining code.
- `src/layout/LayoutBox.cpp`, `src/layout/FloatTableLayout.cpp`,
  `src/render/PaintCommand.cpp`, `src/render/BitmapRenderer.cpp` — the same
  byte of bits reaches `measure_text`, `draw_text` and `DrawTextCommand`, so
  the painter draws the glyphs layout measured. `MeasureKey` carries the bits
  too: two runs that differ only in caps are different widths, and a cache that
  ignored them would serve one for the other.
- `src/js/DomStyleBindings.cpp` — generated content (`::before`/`::after`) is
  measured by the object model from computed values rather than from a layout
  style handle, so it reads `font-variant-caps` and passes the bits itself.

Two of this phase's own mistakes are worth the line. The first draft of the
suite expected `pcap` to leave capitals alone *and* `c2pc` to leave them alone,
which is the same claim twice and wrong once: `c2pc` is what turns capitals
over, and the fixture's own HarfBuzz answer said so. And the paint assertion
first expected the ink to be 24 columns narrower -- the advances' difference --
where it is 16: the substituted glyph keeps the *outline* of the character it
stands for and only its advance is its own, so three squares still paint 20px
of ink while the pen moves 12.

## What it was measured with

- `tests/font/1349-make-caps-fixtures.py` builds `tests/font/1349-caps.ttf`
  from `tests/wpt/fonts/Ahem.ttf` with fontTools 4.69.1's `feaLib`: one added
  glyph per substituted character, a copy of that character's own square with
  an advance of its own, and the six features of §6.2. Ahem's glyphs are all
  one em wide, so a substitution into a same-shaped glyph would be invisible in
  a width; these advances are what make the answer a number. The generator
  re-reads the file it wrote and records the family, the hashes, the feature
  tags and every substitution in `tests/font/1349-caps-manifest.json`.

  | feature | characters | advance |
  | :--- | :--- | ---: |
  | `smcp`  | `a` `b` `f` `i` | 600 |
  | `c2sc`  | `A` `B` | 620 |
  | `pcap`  | `c` `d` | 520 |
  | `c2pc`  | `C` `D` | 540 |
  | `unic`  | `e` `E` | 560 |
  | `titl`  | `F` | 580 |

- `tests/suites/1349-font-variant-caps-asks-the-font-for-its-caps.cpp`, 92
  checks: the six features through `TrueTypeFont::shape_glyphs` in font units
  (glyph ids move as well as advances; a character a feature does not name is
  untouched; `pcap` alone leaves capitals alone and `c2pc` is what turns them
  over; ligature flags and caps bits do not interfere); the five layout widths
  above through a `@font-face` page; the cascade (inherited, `inherit`,
  `normal`, both shorthands' resets and the caps component `font-variant`
  now carries, `all: unset`, `all: revert`, `banana`, `lining-nums`, two caps
  keywords refused, `var()`, `initial`); the reader answering each of the six
  keywords and the inherited one; the painted run (the command carries the bits
  and the ink stops at column 59 against 43); and generated content measured
  with the caps its own font draws.
- `make verify-caps-features` (`tools/shaping/verify_caps_features.py`) — the
  independent oracle. One face, one text per value, asked of HarfBuzz
  (`uharfbuzz`, the pinned version `tools/shaping/requirements.txt` already
  names) with §6.2's features for that value and of this engine through the
  production `shape_glyphs` by way of the test-only probe; the glyph arrays
  must agree exactly -- id, both advances, both offsets, cluster -- with no
  tolerance. **9 cases, 0 disagreements.** Two of the nine are the negative
  side (`smcp` on `xyz`, `titl` on lowercase) where a feature that names
  nothing must change nothing. `make verify-caps-features-self-test` mutates a
  field of an expected array and requires the comparator to notice, and checks
  the bits against `FontRenderer.hpp`'s.
- The oracle is not vacuous, and this was shown rather than asserted: the probe
  asked for `abfAB` with no caps bits answers `[[67,1000…],[68,1000…],
  [72,1000…],[35,1000…],[36,1000…]]` and with the `smcp` bit answers
  `[[278,600…],[279,600…],[280,600…],[35,1000…],[36,1000…]]` -- which is what
  the phase would have been measured against before it existed, and it differs.
- `make test`: **1184 of 1184 suites pass**, the new one among them. The
  registry is put back the way each suite found it (`RestoreFonts`, the same
  guard Phase 1325's suite uses), because a family left behind would be counted
  by `font_family_selects_a_face`.
- `make diff-computed`, `make render-conformance` and `make reference-diff` are
  unchanged: no computed value that was already answered moved, and the pixel
  corpus is font-independent by design.

## What is still open

- **Synthesis.** Chromium draws small caps for a font that has no `smcp` by
  uppercasing and shrinking the capitals; this engine draws the lowercase
  glyphs it was given. §6.2 does not require the substitution to exist, and the
  browser's answer is a fallback this phase does not claim --
  [`docs/tasks/1349-small-caps-a-font-does-not-have.md`](../tasks/1349-small-caps-a-font-does-not-have.md).
- **Canvas `ctx.fontVariantCaps`** is still an attribute that selects no face,
  as its own row in `AGENTS.md` already says: `Canvas2D` shapes without the
  flags, and the DOM and the canvas would answer differently for the same font.
- **`font-variant`'s other components** -- `historical-forms`, `lining-nums`,
  `slashed-zero`, the east-asian and alternates groups -- are still accepted by
  the shorthand and dropped. They are features of their own (`hist`, `lnum`,
  `zero`, …) and the same channel would carry them.
- **`font-feature-settings`** still reads only `liga`/`clig`; §6.2's six tags
  are reachable through `font-variant-caps` and not through a raw
  `"smcp" 1` pair.
