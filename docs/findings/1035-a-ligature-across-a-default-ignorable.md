# 1035. Default-ignorable ligature behavior, script boundaries, and bidi wrapping disagreed with HarfBuzz and Chromium

Between two ligating letters (`A` and `B` in `tests/font/977-space.ttf`), the
shaper formed a ligature across seven default-ignorable code points where
Chromium 158 formed none (`U+17B4`, `U+180B`, `U+180E`, `U+2065`, `U+FFF0`,
`U+FFF8`, `U+E0020`), and refused a ligature across four where Chromium formed
one (`U+202C`, `U+2064`, `U+206A`, `U+206F`). Five distinct mechanisms produced
these eleven mismatches plus adjacent `U+180F`, `U+200F`, `U+202E`, CSS
ligature, bidi-override, and `Canvas2D` regressions:

1. **Mapped `Default_Ignorable_Code_Point` visibility in `FontRenderer::shape_text`**:
   Non-joiner default ignorables mapped by a font had no face-continuation and
   skip-hiding path alongside join controls and variation selectors. Unmapped
   controls split `FaceRun`s into separate shaping calls (blocking `liga` across
   `U+2064`, `U+206A`, `U+206F`), and `apply_bidi_to_line` split `U+202C` (PDF) /
   `U+2069` (PDI) out of fragments or allowed page-level `PDF`/`PDI` to pop CSS
   `unicode-bidi` synthetic wrappers (`embed`, `isolate`, `bidi-override`).
2. **Script itemization and `is_default_ignorable` gaps**: `is_default_ignorable`
   stopped at `U+180E` instead of `U+180F` (`MONGOLIAN FREE VARIATION SELECTOR
   FOUR`). `classify_codepoint_script` lacked `Script=Khmer` (`khmr`,
   including `U+17B4..U+17B5`), `Script=Mongolian` (`mong`, including
   `U+180B..U+180F`), and `Script=Unknown` (`Zzzz`) for unassigned `Cn` ranges
   (`U+2065`, `U+FFF0..U+FFF8`, `U+E0000`, `U+E0002..U+E001F`, `U+E0080..U+E00FF`,
   `U+E01F0..U+E0FFF`), coalescing them into adjacent Latin/Cyrillic runs.
   Tag characters (`U+E0020..U+E007F`) and Mongolian variation selectors were
   wrongly given `kSkipIgnorableBit` unconditionally regardless of GDEF/LookupFlag.
3. **OpenType `liga`, `IgnoreMarks`, and CSS ligature switches**: HarfBuzz
   disables `liga` under `khmr`, keeps `U+200C` (`ZWNJ`) un-ignored under
   `IgnoreMarks` across Latin, Arabic, and Mongolian, and requires
   Arabic/Syriac/N'Ko `ZWJ` (`U+200D`) to be glyph-mapped with `GDEF Mark` +
   `IgnoreMarks` rather than unconditionally skipped. Furthermore, `orig_cont`
   cluster merging detached leading script-split continuation marks such as
   `U+17B4`/`U+180B`, and CSS `font-variant-ligatures` / `font-feature-settings`
   were not wired into `StyleResolver` / `CssParser` / `DomStyleBindings` /
   `FontRenderer` with full CSSOM grammar validation, `font` shorthand
   reset/collapse, canonical computed order (`common` -> `discretionary` ->
   `historical` -> `contextual`), and `font-variant` multi-keyword expansion.
4. **Pre-bidi inline measurement and RTL override visual shaping**: In
   `src/layout/LayoutBox.cpp`, `collect_items` measured a whole text word before
   `apply_bidi_to_line` split it across directional controls (`U+200F` RLM,
   `U+202E` RLO), and `apply_bidi_to_line` rescaled the resulting fragments to
   the unsplit pre-bidi advance (`32px`), colliding rendered `'A'` and `'B'`.
   RTL override runs (`<bdo dir="rtl">`) also shaped in logical rather than
   visual order (`pre_reversed`), falsely ligating `AB`.
5. **Canvas plain-text run splitting**: `CanvasRenderingContext2D::layout_text`
   shaped entire strings in one logical/RTL call instead of breaking on Blink's
   `TreatAsZeroWidthSpaceInComplexScript` set (`U+00AD`, `U+180E`, `U+200B`,
   `U+200E`, `U+200F`, `U+202A..U+202E`, `U+FEFF`) and UAX #9 RTL/`U+2067`
   (`RLI`) boundaries (while keeping unmatched `U+2066`/`U+2068`/`U+2069` in LTR
   runs and unmatched `U+2069` in RTL runs, matching Chromium 158).

Phase 1035 fixes all five layers across CSS, bidi, shaper, and Canvas2D,
bringing all 31 code points in Row 97's table plus `U+180F`, `U+200F`,
`U+202E`, `font-variant-ligatures`, `<bdo dir="rtl">`, and `Canvas2D` into
agreement with HarfBuzz 12.1.0 and Chromium 158. The
[phase](../phases/1035-a-ligature-across-a-default-ignorable.md) records the
full verification across unit suites, sanitizers, CSSOM/style differentials, and
Chromium 158 DOM/Canvas/PNG trials.
