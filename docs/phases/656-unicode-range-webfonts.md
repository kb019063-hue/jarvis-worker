# Phase 656 — unicode-range restricts composite webfont use

Agent: Virel. Finding 656. Task: ROADMAP.md Tier 1 item 1 / Wave 1 Fonts
and shaping. Base `d95055eae97fa9e508df778bfcf94a6e8c9b72c8`.

## The gap

WOFF 1 delivery works since Phase 652, but `unicode-range` was not stored by
the CSS parser or carried to the font registry. The latest face of a family
was therefore selected regardless of the range it declared. A font could
be downloaded for an unrelated character, used outside its declared range,
and displace an earlier member of a composite font. A selected member with
no glyph fell directly to system fallback instead of an earlier member.

## Contract

CSS Fonts 4, `unicode-range` descriptor, composite fonts, font matching and
first available font, at CSSWG source commit
`0cbf43ab372183e270a8e84517c3f36e91301fa6` (`css-fonts-4/Overview.bs`).
WPT source snapshot `b5bed9ac87bd07182fa0466ddc9478ad62a686d6`, notably
`css/css-fonts/font-face-unicode-range-2.html`,
`font-face-unicode-range-no-match-no-download.html`, and
`font-face-unicode-range-stretch-isolation.html`.

- One to six hexadecimal digits after `U+` / `u+`, inclusive intervals,
  or trailing wildcard question marks; comma-separated unions.
- A bad token, reversed interval, out-of-Unicode endpoint or wildcard
  expansion invalidates the **whole descriptor**, not the rule or a preceding
  valid descriptor. Initial coverage is U+0–10FFFF. Descriptor `!important`
  is invalid. Ranges are sorted and merged after successful parsing only.
- Match the supported style/weight descriptors **before** coverage. Identical
  descriptors form a composite face. Its members are checked in reverse
  declaration order; range coverage gates loading, then actual cmap coverage
  gates use. A different weight is not eligible merely because it has a glyph.
- Family lists containing subset faces retain their remaining families for
  per-character fallback. The former collapse-to-first-id representation is
  insufficient for `OnlyX, Base` when rendering Y. Existing lists without
  subset faces keep their historical ids/behavior (see limitations).
- Metrics/baseline calls without a character ask for the **first available
  font**, excluding fonts whose range does not include U+0020. Such calls
  must not accidentally download an unrelated subset just for its metrics.
- RTL run reuse must not bypass range matching merely because the previous
  font's actual cmap covers the next character. Join controls still follow
  their existing shaping cluster behavior.

`FontFaceRule` carries normalized intervals through `DocumentStyles` to
`register_webfont`. `family_face` selects the composite member; its existing
lazy loading work is factored into `load_family_entry`. The registry's
8-face cache remains bounded. Subsets expose the old cache's pointer-lifetime
problem: growing its vector or evicting it while shaping multiple subsets
could invalidate earlier glyphs' faces. Cached family fonts now have shared
ownership, and shaped glyphs retain their family-font owner. The standalone
suite shapes and rasterizes **12 subsets** across the eight-face cache limit.
Registration clears the glyph cache so an old family bitmap cannot bypass
newly registered subset rules. Legacy pair kerning also resolves the right
character's face before treating the pair as same-face.

## Independent evidence

`tests/font/656-make-range-fixtures.py` uses **fontTools 4.69.1**, not engine
code, to derive three tiny fonts from the existing public-domain/CC0 Ahem:
20px X/Y advances of 20 (narrow), 40 (wide), and 60 (missing-X face, whose
cmap deliberately lacks X). Outline geometry remains the original Ahem
20 × 20 solid square at 20px. The independent readback's sizes, cmap facts,
advances and hashes are in `656-range-oracle.json`; provenance/license are
in `tests/font/README.md`.

`tests/font/656-check-range-render.py` uses the real CLI, data-URL CSS fonts,
and the independent Python PNG reader. Three characters `XYX` expose both
first and second advances; two characters with trailing whitespace would
not reveal the second character's wrong advance. Eight cases exercise single
codepoints, wildcard and interval forms, reverse-order overlap, missing cmap,
no-match, invalid-after-valid descriptors and next-family fallback. Expected
black ink extent and **1,200-pixel** area come from the independent metrics
and unchanged Ahem outlines. This is not an external-browser screenshot
oracle. The same script scores **1/8 on the saved base, 8/8 after**.

`tests/suites/656-unicode-range-webfonts.cpp` passes **2,632 checks** alone:
parser syntax/semantic boundaries, transactional descriptor precedence,
normalized union, independent advances/cmap, lazy fetch counters, overlap,
source/cmap failure within a composite, next-family fallback, no unrelated
metric/paint fetch, weight isolation, face ownership across eviction and
actual CSS layout width (XYXY = 120px). Includes 600 seeded valid/invalid
interval pairs, supplementary-range boundary fetch counters, and Hebrew
Alef/Bet mapped independently to Ahem glyphs to catch RTL range bypass
(20px text advances 40 + 20 = 60px).

```sh
python3 -m pip install --target build/656-python-deps fonttools==4.69.1 lxml
PYTHONPATH=build/656-python-deps python3 tests/font/656-make-range-fixtures.py
make suite SUITE=tests/suites/656-unicode-range-webfonts.cpp
python3 tests/font/656-check-range-render.py --binary build/litebird
# Pushed before the prescribed own-suite sanitizer invocation:
make -j2 asan-suite SUITE=tests/suites/656-unicode-range-webfonts.cpp
```

## Final gates and cost

Implementation `0ca66d2`: `make -j1 test` passes **675/675 engine suites**
and **114/114 cross-origin checks**; the final standalone suite passes
**2,632 checks**. The first broad run found the old RTL fallback-run
preservation had been removed too broadly, splitting Arabic around a space.
Strict per-character rematching is now limited to families/lists with subset
ranges; unrestricted RTL behavior and the baseline assertions are preserved.
No expectation was weakened. Final browser/differential/render gates,
canonical sanitizer, isolated fuzz and controlled cost measurements remain
pending; do not read plain green as those gates having completed. Full local
`make asan`, `make asan-unit` and `make deep` are prohibited; CI owns the
full sanitizer/deep run before landing. Generated dependencies, corpora,
binaries and logs stay in ignored build paths. No scoreboard expectations,
floors, metrics or README suite count are changed.

## Still open

WOFF2, CFF, variable fonts, font-stretch/small caps/ligature controls and
oblique angles remain roadmap gaps. This is not general CSS Fonts matching
completion: the historical first-family-only handling for lists without
subset webfonts, grapheme/variation-sequence fallback, general asynchronous
font-loading lifecycle and negative caching are not repaired here. Matching
still uses only the style/weight features the registry already supported.
An effective range is intersected with cmap at glyph selection time; no new
font subset file is generated in response to the descriptor.
