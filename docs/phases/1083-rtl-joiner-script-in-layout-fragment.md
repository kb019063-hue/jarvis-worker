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
   `script_context`. When preserved, reading raw `paragraph.levels[k]` leaves
   X9-removed code points at the explicit `base_level` (`0`/`1`), splitting
   surrounding level-1 RTL and level-2 LTR runs; furthermore, HTML `[dir]`
   (`ltr`/`rtl`/`auto`) on non-`<bdo>` inline elements previously set only
   `direction` without `unicode-bidi: isolate`, and `apply_bidi_to_line_impl`
   dropped synthetic `LRI`/`RLI`/`PDI` sentinels before L2 reordering and opened
   nested wraps from `fragment.style` alone (losing ancestor `<span dir="rtl">`
   isolation). Without `[dir]` isolation and synthetic isolate sentinels across
   L2, an isolated `<span dir="rtl">`, `<span dir="ltr">`, or
   `<span style="unicode-bidi: isolate">` holding only `ZWJ`/`ZWNJ`/`CGJ`/`SHY`/`WJ`
   at the start of a `dir="ltr"` paragraph before Hebrew/Arabic escaped into the
   following RTL run instead of staying at its isolate boundary on the left.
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

- **`src/css/StyleResolver.cpp`, `src/js/DomStyleBindings.cpp`**:
  - Added HTML §15.3.5 `[dir="ltr"|"rtl"|"auto"]` presentational hint
    `unicode-bidi: isolate` for non-`<bdo>` HTML elements when `unicode-bidi` is
    undeclared by CSS rules (author declarations such as `unicode-bidi: normal`
    or `embed` still win, `<bdo>` keeps `bidi-override`, and invalid/empty `dir`
    values leave `unicode-bidi: normal`).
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
  - Updated `apply_bidi_to_line_impl` to walk the fragment's `InlineNode` ancestor
    chain (keyed by `owner`) so nested isolate/embed/override scopes open and
    close in tree order (`para_wraps` emitted only for `BidiOverride` /
    `IsolateOverride`), retain non-removed synthetic isolate sentinels as
    zero-fragment runs during L2 reordering (`kNoFragment`), and preserve
    standalone X9-removed fragments (`!frag_has_non_removed`) at the resolved
    bidi level of the following non-removed character or synthetic isolate
    boundary (stopping at `synthetic[p]` so isolated spans keep their boundary
    level), while propagating intra-fragment `piece.script_context` and keeping
    Phase 1035's `<bdo dir="rtl">` cluster attachment intact.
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
    float/table sizing, `dir="rtl"` X9 fragment preservation, `[dir]`
    `unicode-bidi: isolate` cascade & `getComputedStyle` (including `<bdo>` and
    author overrides), isolated standalone joiner/CGJ spans (`wr2` / `iso` /
    nested isolate edge cases) via DOM `getClientRects()`/`getBoundingClientRect()`,
    `Canvas2D` `measureText`/`fillText`, and direct `TrueTypeFont::shape_glyphs(...,
    pre_itemized_scripts)`.

## Verification

- `make test` (merged tree with `origin/main` `d6b9722fe`):
  **1006 / 1006** engine test suites + **114 / 114** cross-origin checks pass (`0` failures).
- ASan + UBSan (`build-asan/test_suite`, `ASAN_OPTIONS=detect_leaks=0`):
  `1083-rtl-joiner-script-in-layout-fragment`, `468`, `817`, `977`, `1035`, `1042`,
  `955`, `890`, `912`, `927`, `854`, `863`, `871`, `476`, `501`, `990`,
  `canvas_measure_text_arguments_alignment_and_baseline_metrics`,
  `bidi_reorders_hebrew_and_arabic_runs`, `canvas2d_and_html_paint_arabic_cursive_and_contextual_glyphs`,
  `multiscript_itemization_visual_rtl_and_bidi_mixed_runs`,
  `shared_computed_style_deduplicates_boxes_and_fragments`, and
  `per_glyph_font_fallback` (**22 / 22** suites) plus ASan `make bidi-conformance`
  (**861,948 / 861,948**) pass with zero sanitizer findings.
- `tests/font/977-check-ignorable-render.py --binary build/927-cli`: **516 / 516** PASS;
  `--diagnostic-fragments`: **10 / 10** PASS (formerly `0 / 10`).
- `tests/font/977-check-browser-ink.py --before /tmp/watch/pm/litebird --after build/litebird`:
  **526** cases vs Chromium `158.0.0`, `main 0 wrong, now 0 wrong; 0 mended, 0 LOST`
  (all 10 RTL joiner cases match Chromium `160` area / `10` extent).
- `tests/font/927-check-devanagari-script-render.py --binary build/927-cli`: **211 / 211** PASS;
  `--diagnostic-normalization`: **10 / 10** PASS.
- Lander Chromium `158.0.0` layout/fragment trial pages vs `origin/main` `d6b9722fe`:
  - `wr` (`17,660` lines / `5,994` `--cases ' | '` cases): `main 8,552, with it 7,789; mended 763, LOST 0`
    (`LOST 0 case(s)`), shared differing numeric lines `nearer=765, eq=7,024, farther=0`.
  - `wr2` (`17,281` lines): `main 3,990, with it 0; mended 3,990, LOST 0` (eliminating all 75
    first-answer lost lines and all 225 prior `wr2` diffs).
  - `iso` (`161` lines): `main 130, with it 41; mended 89, LOST 0` (eliminating all 30
    prior lost lines; remaining 41 are pre-existing on `main`).
  - `isoc` (`321` lines): `main 202, with it 82; mended 120, LOST 0` (all 60
    isolated-placement lines plus 60 left-edge lines mended; remaining 82 are
    pre-existing `padding`/`width` and plain-span `arabic arabic-indic` diffs
    from `main`).
  - `fr` (`2,101` lines): `main 900, with it 900; mended 0, LOST 0`.
  - `fr3` (`1,299` lines): `main 746, with it 736; mended 10, LOST 0`.
- Standalone Chromium `158.0.0` probes (`probe_iso_edge` `10/10`, `probe_nested` `5/5`,
  `probe_wr2`, `probe4` `4/4`, and `probe_dir` matching Chromium except `<bdo>` keeping
  `bidi-override` as required by suites `468`/`1035`).
- `--dump-layout` timings on core 0 vs `origin/main` `d6b9722fe`: `800` Latin
  `428.4 → 416.5 ms`, `800` Hebrew `985.9 → 1,024.0 ms`, `400` mixed `597.7 → 620.2 ms`,
  `800` mixed `991.4 → 1,069.8 ms`, `fr3` `126,756 → 119,949 ms`.
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py`, and
  `python3 tools/ci/check_numbers.py` pass cleanly.
