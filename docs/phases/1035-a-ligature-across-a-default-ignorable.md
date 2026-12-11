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

## What changed

- **`include/litebird/render/FontRenderer.hpp`, `src/render/FontRenderer.cpp`**:
  - Added `kGsubFeatLiga` so OpenType `liga` lookups can be toggled per script
    separately from always-on global features, disabling `liga` on `kTagKhmr`
    (matching HarfBuzz `hb-ot-shaper-khmer.cc`) while leaving `rlig`/`clig` and
    other scripts' `liga` active.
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
  - Updated `FontRenderer::shape_text` so default-ignorable code points remain on
    the preceding resolved font face (rather than splitting into separate
    `.notdef` / fallback runs) and are omitted from visible non-ignorable glyph
    probes (`vis`).
- **`src/layout/LayoutBox.cpp`**:
  - Updated `apply_bidi_to_line_impl` to track nested page isolate/embed
    depths separately from CSS `unicode-bidi` synthetic wrappers so unmatched page
    `U+2069` (`PDI`) or `U+202C` (`PDF`) cannot prematurely close a CSS element's
    isolate/override/embed wrapper.
  - Kept X9-removed non-synthetic controls attached to their enclosing run
    when they share one fragment and do not disrupt level runs or paragraph
    direction detection, and merged contiguous same-fragment RTL sub-runs split
    only by X9-removed controls back into a single shaping fragment.
  - Added `measure_text_word_for_bidi` in `collect_items` so inline word items
    containing non-ASCII controls measure the actual post-bidi fragments when bidi
    splits a word, avoiding width squashing on `U+200F`/`U+202E`.
- **`tests/suites/1035-a-ligature-across-a-default-ignorable.cpp`**:
  - Added standalone suite covering all 31 Row-97 table entries + extended
    default ignorables across `tests/font/977-{space,unmapped-space,no-space}.ttf`,
    DOM layout widths across `U+200F`/`U+202E`/`U+2066..U+2069`, Khmer `liga` vs
    `rlig` synthetic SFNTs, Latin/Arabic/Mongolian `ZWNJ`/`ZWJ`/`180B`/`180F`/`FE00`
    with `LookupFlag={0, IgnoreMarks}`, RTL Arabic `<bdo>`/`div` controls, and
    cross-script Mongolian/Cyrillic cluster assignment.

## Verification

All checks below ran after merging `origin/main` at `79575bf`:

- `make -j1 all`: built `build/litebird`, `build/shaping-probe`, `build/test_suite`,
  and `build/977-cli`.
- `./build/test_suite` and `make test`: **956/956** engine test suites passed
  plus **114/114** cross-origin checks.
- `make -j1 asan-suite` (via `ASAN_OPTIONS=detect_leaks=0`): passed cleanly under
  AddressSanitizer + UndefinedBehaviorSanitizer across `1035` (and re-verified
  under ASan/UBSan across `977`, `796`, `468`, `267`, `467`, `547`, `912`).
- `make shaping-oracle-self-test` and `PYTHONPATH=/tmp/pydeps python3
  tests/font/977-check-ignorable-render.py --binary build/977-cli` (plus
  `--diagnostic-fragments`): **516/516** checks passed, **10/10** controls
  passed.
- `make -j2 bidi-conformance`: **861,948/861,948** (`100.0%`).
- `make render-conformance`: **77/78** + **41/41** reftests (exact ledger),
  **45,016/45,016** `toDataURL` checks.
- `make reference-diff`: **35/35** pages, **308/308** boxes agree with Chromium
  158 (**0** disagree). `make reftests`: **502** pairs, **362** agree, **140**
  ledgered (**0** unexpected).
- `make js-conformance`: **1,154/1,158**; `make dom-conformance`: **678/678**;
  `make url-conformance`: **1,188/1,188**; `make xml-conformance`: **1,718/1,718**.
- Chromium 158 comparison against `origin/main` (`79575bf`):
  - `try.sh` 472-case cross-script/bidi DOM matrix (`/tmp/r1035_matrix`):
    **248** differing on `main`, **17** on this branch, **231 mended, 0 LOST**.
  - 40-case `--render-png` comparison on `tests/font/977-space.ttf` (`/tmp/r1035_png`,
    covering `none`, all 31 table entries, and all 8 note code points):
    `main` **22/40** pixel-exact, this branch **36/40** pixel-exact (**14 mended,
    0 LOST**), with **31/31** table entries matching Chromium 158 pixel-for-pixel
    and `U+180F`, `U+200F`, `U+202E` mended to match Chromium 158 (`256` dark
    pixels, `28px` ink width).
- `check_docs.py`, `check_rows.py`, `check_suites.py`, `check_numbers.py`, and
  `check_ci_parts.py`: all passed with exit code `0`.

## Boundary

- On `tests/font/977-space.ttf`, the four Hangul fillers noted as out-of-table
  in the task (`U+115F`, `U+1160`, `U+3164`, `U+FFA0`) remain unligated `.notdef`
  here (matching HarfBuzz 12.1.0 directly on `977-space.ttf`), whereas Chromium 158
  substitutes a blank host fallback font (`436` vs `315` dark pixels); `U+FE0F`
  already matches Chromium 158 (`292` dark pixels).
- Non-Default_Ignorable controls such as unassigned `U+0378` and Shorthand
  Format Control `U+1BCA0..U+1BCA3` stay unhidden `.notdef` (consistent with
  HarfBuzz 12.1.0 and Chromium 158 shaping behavior, differing only in Chrome's
  `.notdef` advance). Under `<bdo dir="ltr">` (`unicode-bidi: bidi-override`)
  on synthetic Arabic `BEH + TEH`, LTR GSUB receives reversed visual order
  (`TEH + BEH`), differing from Chrome on fonts lacking `TEH + BEH` ligatures.
