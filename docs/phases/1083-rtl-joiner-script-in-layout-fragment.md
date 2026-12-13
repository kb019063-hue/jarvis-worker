# Phase 1083: RTL joiners and default-ignorables preserve script context across layout fragments

Row 141 (`docs/tasks/977-rtl-joiner-loses-its-script-in-layout.md`), [finding 1083](../findings/1083-rtl-joiner-lost-script-across-layout-fragments.md).

## What was wrong

When layout broke an inline run into separate shaping slices — across
trailing joiners after RTL bases (`"\u05d0\u200d"`), inline element boundaries
(`<span>\u05d0</span>\u200d`, `\u05d0<span>\u200d</span>`), `<br>`, `<bdi>`,
whitespace, or UAX #9 bidi run splitting (`\u034f\u05d0` under rule W1 NSM
and odd/even transitions) — each fragment arrived at `FontRenderer` without the
strong script of its neighboring inline fragments. Because
`itemize_codepoint_scripts` defaults isolated `Inherited` code points (such as
`ZWJ`/`ZWNJ`/`CGJ`) to `latn` when no strong script is visible inside that slice,
fonts declaring a `latn`-only `ccmp` substitution for joiners (like
`tests/font/977-consume-space.ttf` and `977-consume-no-space.ttf`) executed
that Latin lookup on RTL fragments and painted `328` black pixels / `22px`
extent instead of `160` / `10px`.

Three related gaps surfaced alongside fragment splitting:
1. On RTL lines (`dir="rtl"` or mixed `ltr`/`rtl` paragraphs),
   `apply_bidi_to_line_impl` skipped UAX #9 X9-removed code points completely
   when building visual runs, silently dropping standalone ignorable fragments
   (`<span>\u200d</span>`) instead of preserving them with their inherited
   `script_context`. Because `bidi_paragraph` leaves X9-removed code points at
   their explicit `base_level` (`0` in `ltr`, `1` in `rtl`), preserving them
   also requires taking the resolved level of the following non-removed
   character on the line (falling back to `paragraph.levels[k]` at line end)
   so they do not split surrounding level-1 RTL or level-2 LTR runs.
2. In `FontRenderer::shape_text`, cluster-order reversal for
   `pre_reversed && visual_rtl` runs reversed `fr.cps` and `fr.byte_offsets`
   without reversing `fr.scripts`, and `shape_glyphs` re-ran
   `itemize_codepoint_scripts(original)` from scratch, discarding the caller's
   `script_context`.
3. `FloatTableLayout::max_content_width` and `CanvasRenderingContext2D::layout_text`
   shaped split slices without outer strong-script context (`active_strong_script`
   and `run_script_context`), and `Canvas2D` passed `0u` rather than `kDfltScriptTag`
   for isolated default-ignorables (`\u200d`), causing `Canvas2D` to paint `alt`
   (`28px` advance / `196` ink) where Chromium 158 measures `0px` and paints `0` ink.

## What changed

- **`include/litebird/render/FontRenderer.hpp`, `src/render/FontRenderer.cpp`**:
  - Added `kDfltScriptTag` (`'DFLT'`), `kZzzzScriptTag` (`'Zzzz'`),
    `is_strong_script_tag`, `classify_codepoint_script`, and
    `strong_script_endpoints`, plus an optional `script_context` parameter
    (default `0u`) on `shape_text`, `measure_text`, and `draw_text`.
  - Updated `itemize_codepoint_scripts` to honor caller `script_context` before
    forward-scanning within the slice, while keeping direct calls with
    `script_context = 0u` (`977-ignorable-oracle.json` `controls-only`,
    `927-devanagari-script-oracle.json` `spaced/digit-*-964/965`, and `955`/`742`
    mark rules) unchanged.
  - Added `std::span<const uint32_t> pre_itemized_scripts` to
    `TrueTypeFont::shape_glyphs`, passed `fr.scripts` from `shape_text`, and
    reversed `fr.scripts` in lockstep with `fr.cps` and `fr.byte_offsets` in the
    `pre_reversed && visual_rtl` path.
- **`include/litebird/layout/LayoutBox.hpp`, `src/layout/LayoutBox.cpp`, `src/layout/FloatTableLayout.cpp`**:
  - Added `script_context` to `InlineFragment` and `InlineItem`; deferred
    inline word width measurement (`measure_text_word_for_bidi`) until the
    inline formatting context's flat logical stream resolves `prev_strong` and
    `next_strong` across `<span>`, `<bdi>`, `<br>`, whitespace, and `U+FFFC`
    atomic inline-blocks/images (falling back to `kDfltScriptTag` when no strong
    script exists in the IFC).
  - Updated `apply_bidi_to_line_impl` to preserve standalone X9-removed
    fragments (`!frag_has_non_removed`) at the resolved bidi level of the
    following non-removed character on the line (falling back to
    `paragraph.levels[k]` at line end so surrounding level-1/level-2 runs stay
    unsplit) and propagate intra-fragment backward/forward strong-script context
    across bidi-split runs (`piece.script_context`), passing
    `piece.script_context` to `measure_text` and keeping Phase 1035's
    `<bdo dir="rtl">` cluster attachment intact.
  - Propagated `active_strong_script` across inline runs and spaces inside
    `FloatTableLayout::max_content_width`, resetting on block boundaries.
- **`include/litebird/render/PaintCommand.hpp`, `src/render/PaintCommand.cpp`, `src/render/BitmapRenderer.cpp`**:
  - Carried `InlineFragment::script_context` onto `DrawTextCommand::script_context`
    (for both normal painting and text background-clip masks) and forwarded it to
    `FontRenderer::draw_text`.
- **`src/render/Canvas2D.cpp`**:
  - Propagated neighboring strong script context (`run_script_context`) across
    `TreatAsZeroWidthSpaceInComplexScript` / bidi-split `Canvas2D` runs, and passed
    `FontRenderer::kDfltScriptTag` when a `measureText`/`fillText` string has no
    strong script so standalone `\u200d`/`\u200c`/`\u034f` produce `0px` advance
    and `0` ink matching Chromium 158.
- **`tests/suites/1083-rtl-joiner-script-in-layout-fragment.cpp`**:
  - Covers `strong_script_endpoints` and `is_strong_script_tag`, all 10 Row-141
    `--diagnostic-fragments` cases across Hebrew/Arabic/Syriac/N'Ko/Thaana in
    `977-consume-space.ttf` and `977-consume-no-space.ttf`, trailing `CGJ`/`ZWNJ`,
    Latin positive controls (`"A\u200d"`, `"A\u200c"`, `"A\u034f"`), unsubstituted
    `977-no-space.ttf` deletion, cross-fragment propagation across `<span>`, `<bdi>`,
    `<br>`, `white-space: pre`, inline-blocks, block isolation, flex/fit-content/
    float/table sizing, `dir="rtl"` X9 fragment preservation and DOM
    `getClientRects()`/`getBoundingClientRect()` placement across standalone X9-removed
    spans and mixed bidi runs, `Canvas2D` `measureText`/`fillText`, and direct
    `TrueTypeFont::shape_glyphs(..., pre_itemized_scripts)`.

## Verification

- `make test` (`f5593f6f`, clean merge of `origin/main` `57654dcc` atop `f0f4b785`):
  **1001 / 1001** engine test suites + **114 / 114** cross-origin checks pass (`0` failures).
- ASan + UBSan (`build-asan/test_suite`, `ASAN_OPTIONS=detect_leaks=0`):
  `1083-rtl-joiner-script-in-layout-fragment`, `977`, `1035`, `1042`, `955`, `890`, `912`, `927`,
  `854`, `863`, `871`, `476`, `501`, `990`, `canvas_measure_text_arguments_alignment_and_baseline_metrics`,
  `bidi_reorders_hebrew_and_arabic_runs`, `canvas2d_and_html_paint_arabic_cursive_and_contextual_glyphs`,
  `multiscript_itemization_visual_rtl_and_bidi_mixed_runs`, `shared_computed_style_deduplicates_boxes_and_fragments`,
  and `per_glyph_font_fallback` (**20 / 20** suites) pass with zero sanitizer findings.
- `tests/font/977-check-ignorable-render.py --binary build/977-cli`: **516 / 516** PASS;
  `--diagnostic-fragments`: **10 / 10** PASS (formerly `0 / 10`).
- `tests/font/977-check-browser-ink.py --before /tmp/watch/pm/litebird --after build/litebird`:
  **526** cases vs Chromium `158.0.0`, `main 0 wrong, now 0 wrong; 0 mended, 0 LOST`
  (all 10 RTL joiner cases match Chromium `160` area / `10` extent).
- `tests/font/927-check-devanagari-script-render.py --binary build/927-cli`: **211 / 211** PASS;
  `--diagnostic-normalization`: **10 / 10** PASS.
- Lander Chromium `158.0.0` layout/fragment trial pages on `f5593f6f` vs `origin/main` `57654dcc`:
  - `wr` (`17,660` lines / `5,994` `--cases ' | '` cases): `main 8,552, with it 7,789; mended 763, LOST 0`
    (`LOST 0 case(s)`); across all `1,526` shared differing lines, `farther=0, nearer=1,526`.
  - `fr` (`2,101` lines): `main 900, with it 900; mended 0, LOST 0`.
  - `fr3` (`1,299` lines): `main 746, with it 736; mended 10, LOST 0`.
- Standalone Chromium `158.0.0` probes (`p3` 11/11 DOM rect parity across standalone `dir="rtl"`
  X9-removed fragments; `cmp7` 11/11 pixel-exact across `<br>`, `fit-content`, `<bdi>`,
  `white-space: pre`, and standalone `\u200d`/`\u034f`/`\u200c`; Canvas2D `measureText`/`fillText`
  `0`/`160`/`356` parity).
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py`, and
  `python3 tools/ci/check_numbers.py` pass cleanly.
