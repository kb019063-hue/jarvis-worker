# Phase 1035: Ligatures, script splitting, and bidi runs across default-ignorable code points

Row 97, [finding 1035](../findings/1035-a-ligature-across-a-default-ignorable.md).

## What was wrong

On `tests/font/977-space.ttf` (`liga` mapping `A` + `B` to one ligature glyph),
seven default-ignorable code points allowed the `AB` ligature where Chromium 158
blocked it (`U+17B4`, `U+180B`, `U+180E`, `U+2065`, `U+FFF0`, `U+FFF8`,
`U+E0020`), and four blocked the ligature where Chromium 158 formed it (`U+202C`,
`U+2064`, `U+206A`, `U+206F`). Three of the task's non-table controls (`U+180F`,
`U+200F`, `U+202E`) also rendered wrongly: `U+180F` painted `.notdef`, and
`U+200F`/`U+202E` split an LTR word in bidi reordering while keeping its
pre-bidi ligature advance, colliding `'A'` and `'B'`.

Across broader contexts compared with Chromium 158 (`tests/font/977-space.ttf`
and `DejaVuSans.ttf`), three related defects also showed once ligatures formed
across default ignorables: `font-variant-ligatures` / `font-feature-settings`
could not turn `liga`/`clig`/`dlig`/`hlig` off (leaving `AB` ligated under
`font-variant-ligatures: none`), `<bdo dir="rtl">` shaped in logical rather
than visual order (`AB` ligated instead of painting `B` then `A`), and
`Canvas2D` shaped plain text through a single `shape_text` call instead of
splitting on Blink's `TreatAsZeroWidthSpaceInComplexScript` set (`U+00AD`,
`U+180E`, `U+200B`, `U+200E`, `U+200F`, `U+202A..U+202E`, `U+FEFF`) and
UAX #9 RTL/`U+2067` bidi runs.

## What changed

- **`include/litebird/render/FontRenderer.hpp`, `src/render/FontRenderer.cpp`**:
  - Added `LigatureFlags` (`liga`, `clig`, `dlig`, `hlig`) and `kGsubFeatLiga`
    so OpenType `liga` lookups can be toggled per script and by CSS
    `font-variant-ligatures` / `font-feature-settings`, disabling `liga` on
    `kTagKhmr` (matching HarfBuzz `hb-ot-shaper-khmer.cc`) while leaving `rlig`
    and other scripts' `liga` active.
  - Extended `is_default_ignorable` to include `U+180F`, and updated
    `classify_codepoint_script` to classify Unicode 17 `Script=Khmer` (`khmr`,
    including `U+17B4..U+17B5`), `Script=Mongolian` (`mong`, including
    `U+180B..U+180F`), and unassigned `Other_Default_Ignorable_Code_Point`
    `Cn` ranges (`Zzzz`: `U+2065`, `U+FFF0..U+FFF8`, `U+E0000`, `U+E0002..U+E001F`,
    `U+E0080..U+E00FF`, `U+E01F0..U+E0FFF`) so they break Latin/other runs.
  - Added `kNoIgnoreMarksBit` on `U+200C` (`ZWNJ`) so `next_unignored`,
    `prev_unignored`, and `apply_gsub_lookup_at` keep `ZWNJ` un-ignored even
    under `LookupFlag IgnoreMarks`. Kept `U+200D` (`ZWJ`) in `Arab`/`Nko`/`Syrc`,
    Mongolian variation selectors (`U+180B..U+180D`, `U+180F`), and Tag blocks
    (`U+E0020..U+E007F`) free of unconditional `kSkipIgnorableBit` (relying on
    normal GDEF `Mark` + `IgnoreMarks` rules instead, matching HarfBuzz 12.1.0).
  - Updated `orig_cont` cluster merging so default-ignorable continuation marks
    (`U+17B4..U+17B5`, `U+180B..U+180F`) stay attached to their base cluster across
    script run boundaries without regrowing non-ignorable cross-script clusters
    such as `U+0483`.
  - Updated `FontRenderer::shape_text` with `pre_reversed` support for
    pre-reversed visual-order RTL slices (`<bdo dir="rtl">` / `Canvas2D`
    odd-level runs), kept default-ignorable code points on the preceding
    resolved font face (rather than splitting into separate `.notdef` /
    fallback runs), and omitted them from visible non-ignorable glyph probes
    (`vis`).
- **`include/litebird/css/StyleResolver.hpp`, `src/css/StyleResolver.cpp`, `src/css/CssParser.cpp`, `src/js/DomStyleBindings.cpp`, `include/litebird/render/PaintCommand.hpp`, `src/render/PaintCommand.cpp`, `src/render/BitmapRenderer.cpp`**:
  - Wired `font-variant-ligatures`, `font-feature-settings`, `@supports`, `font`
    and `font-variant` shorthand expansion/decomposition/reset, CSSOM
    `CSSStyleDeclaration`, `all: inherit` / `font-family: initial|inherit|unset`,
    and `DrawTextCommand::font_ligatures` through `StyleResolver`, `CssParser`,
    `DomStyleBindings`, and `BitmapRenderer` to `FontRenderer` and
    `GeneratedFont` pseudo-element measurement.
  - Enforced CSS Fonts 4 §6.11 `font-variant-ligatures` grammar (`normal`,
    `none`, or at most one keyword from each of the four groups, rejecting
    bogus `only-*` / `no-contextual-alt` tokens and invalid combinations across
    stylesheets, `@supports`, `setAttribute("style", ...)`, `setProperty`,
    property setters, and `cssText =`), canonical computed serialization order
    (`common` -> `discretionary` -> `historical` -> `contextual`), `font`
    shorthand declaration-block reset and collapse with trailing
    `font-variant-ligatures: normal`, the 4-prefix-slot limit in `font`, and
    `put_together("font")` guards ensuring non-CSS2 `font-variant-*` or altered
    resettable font longhands leave `getComputedStyle(el).font` empty (`""`).
  - Extended `StyleResolver::expand_shorthand("font-variant")` to parse mixed
    multi-keyword `font-variant` values (such as `small-caps no-common-ligatures`
    or `small-caps tabular-nums`) into `font-variant-ligatures` (`normal` or
    the ligature keywords).
- **`src/layout/LayoutBox.cpp`, `src/layout/FloatTableLayout.cpp`**:
  - Updated `apply_bidi_to_line_impl` to track nested page isolate/embed
    depths separately from CSS `unicode-bidi` synthetic wrappers so unmatched page
    `U+2069` (`PDI`) or `U+202C` (`PDF`) cannot prematurely close a CSS element's
    isolate/override/embed wrapper.
  - Kept X9-removed non-synthetic controls attached to their enclosing run
    when they share one fragment and do not disrupt level runs or paragraph
    direction detection, merged contiguous same-fragment RTL sub-runs split
    only by X9-removed controls back into a single shaping fragment, and
    passed `pre_reversed` visual order for RTL override runs (`<bdo dir="rtl">`).
  - Added `measure_text_word_for_bidi` in `collect_items` (and passed style
    ligature flags in `LayoutBox.cpp` / `FloatTableLayout.cpp`) so inline word
    items containing non-ASCII controls measure the actual post-bidi fragments
    when bidi splits a word, avoiding width squashing on `U+200F`/`U+202E`.
- **`src/render/Canvas2D.cpp`**:
  - Split `layout_text` plain-text shaping runs on Blink's
    `TreatAsZeroWidthSpaceInComplexScript` set (`U+00AD`, `U+180E`, `U+200B`,
    `U+200E`, `U+200F`, `U+202A..U+202E`, `U+FEFF`) and UAX #9 bidi run
    boundaries when RTL text or `U+2067` (`RLI`) is present, reversing visual
    odd-level runs with `pre_reversed = true` so `measureText` and `fillText`
    match Chromium 158 while leaving `ctx.direction` non-driving on standalone
    RTL runs (`417`).
- **`tests/suites/1035-a-ligature-across-a-default-ignorable.cpp`**:
  - Added standalone suite covering all 31 Row-97 table entries + extended
    default ignorables across `tests/font/977-{space,unmapped-space,no-space}.ttf`,
    DOM layout widths across `U+200F`/`U+202E`/`U+2066..U+2069`, Khmer `liga` vs
    `rlig` synthetic SFNTs, Latin/Arabic/Mongolian `ZWNJ`/`ZWJ`/`180B`/`180F`/`FE00`
    with `LookupFlag={0, IgnoreMarks}`, `font-variant-ligatures` /
    `font-feature-settings` / `font` shorthand / `font-variant` / CSSOM grammar,
    reset, collapse, canonical computed order, `@supports`, and painted bitmap
    checks, `<bdo dir="rtl">` / `<bdo dir="ltr">` bidi-override shaping, and
    `Canvas2D` `measureText`/`fillText` across Latin and Arabic controls.

## Verification

All checks below ran on the current workspace merged onto `origin/main` at
`10e357f38` (including `#1032` and `#1003`):

- `make -j"$(nproc)"`: exited `0`.
- `make test`: **973/973** engine test suites passed plus **114/114**
  cross-origin checks.
- `ASAN_OPTIONS=detect_leaks=0 python3 tools/ci/one_suite.py ./build-asan/test_suite ...`:
  passed cleanly under AddressSanitizer + UndefinedBehaviorSanitizer across
  13 suites (`1035`, `1032`, `888`, `1003`, `417`, `467`, `468`, `796`, `871`,
  `890`, `912`, `977`, `1034`).
- `make shaping-oracle-self-test`: passed.
- `make bidi-conformance`: **861,948/861,948** (`100.0%`).
- `make render-conformance`: **77/78** + **41/41** reftests (exact ledger),
  **45,016/45,016** `toDataURL` checks.
- `make reference-diff`: **35/35** pages, **308/308** boxes agree with Chromium
  158 (**0** disagree). `make reftests`: **502** pairs, **362** agree, **140**
  ledgered (**0** unexpected).
- `make diff-selectors diff-computed diff-style-api diff-declarations diff-values`:
  **5,542/5,542** selector questions (`0` drift) plus exact ledgers across
  computed styles (`13`), style API (`0`), declarations (`0`), and values (`200`).
- `make js-conformance dom-conformance url-conformance xml-conformance`:
  `js` **1,154/1,158** (`99.7%`); `dom` **678/678** (`100.0%`); `url`
  **1,188/1,188** (`100.0%`); `xml` **1,718/1,718** (`100.0%`).
- Chromium 158 comparison (`tools/watch/try.sh`) against `origin/main` (`10e357f38`):
  - `lig` (18,460 lines): **10,342** differing on `main`, **9,563** with #1035
    (**779 mended, LOST 0**).
  - `font` (20,970 lines): **4,602** differing on `main`, **4,524** with #1035
    (**78 mended, LOST 0**).
  - `fsh2` (57,873 lines): **9,122** differing on `main`, **8,762** with #1035
    (**360 mended, LOST 0**).
  - `sup_lig` (66-line probe for `font-variant-ligatures` / `font-feature-settings`
    / `font-kerning` / `font-variant`): **40** differing on `main`, **37**
    with #1035 (**3 mended, LOST 0**).
  - Prior to merging `#1032` (`ce08bc37` on `12f83efe`), the 54-case `Canvas2D`
    trial (`58 mended, 0 LOST`) and 61-case `--render-png` DOM ink trial
    (**61/61** match Chromium 158, `33 mended, 0 LOST`) also passed.
- `check_docs.py`, `check_rows.py`, `check_suites.py`, `check_numbers.py`, and
  `check_ci_parts.py`: all passed with exit code `0`.

## Boundary

- On `tests/font/977-space.ttf`, the four Hangul fillers noted as out-of-table
  in the task (`U+115F`, `U+1160`, `U+3164`, `U+FFA0`) remain unligated `.notdef`
  here (matching HarfBuzz 12.1.0 directly on `977-space.ttf`), whereas Chromium 158
  substitutes a blank host fallback font (`436` vs `315` dark pixels); `U+FE0F`
  already matches Chromium 158 (`292` dark pixels in DOM, `153` dark / `26px` ink
  in Canvas `fillText`).
- Non-Default_Ignorable controls such as unassigned `U+0378` and Shorthand
  Format Control `U+1BCA0..U+1BCA3` stay unhidden `.notdef` (consistent with
  HarfBuzz 12.1.0 and Chromium 158 shaping behavior, differing only in Chrome's
  `.notdef` advance). Under `<bdo dir="ltr">` (`unicode-bidi: bidi-override`)
  on synthetic Arabic `BEH + TEH`, LTR GSUB receives reversed visual order
  (`TEH + BEH`), differing from Chrome on fonts lacking `TEH + BEH` ligatures.
