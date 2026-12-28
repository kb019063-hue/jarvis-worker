# 1083. RTL joiners and default-ignorables lost script context across layout fragments, bidi splits, and Canvas2D runs

Reproducing `docs/tasks/977-rtl-joiner-loses-its-script-in-layout.md` with
`tests/font/977-consume-space.ttf` and `tests/font/977-consume-no-space.ttf`
(where `ccmp` substitutes `CGJ`/`ZWNJ`/`ZWJ` with visible `alt` under `latn`
only) showed four distinct places where script itemization stopped at slice
boundaries instead of inheriting surrounding inline script context:

1. **Fragment-by-fragment shaping without IFC script context**:
   `collect_items` measured each word eagerly before seeing neighboring runs,
   and `InlineFragment` / `DrawTextCommand` carried no script tag. When a
   trailing `\u200d` sat in a separate inline word/span, after `<br>`, inside or
   after `<bdi>`, after whitespace, or after a leading `\u034f` split by bidi
   W1 NSM rules, `itemize_codepoint_scripts` only saw `Inherited` code points
   and defaulted to `kTagLatn`, executing `latn` `ccmp` (`328` black pixels /
   `22px` extent instead of Chromium 158's `160` / `10px`). Conversely, a
   standalone ignorable (`<div>\u200d</div>` or `ctx.fillText("\u200d")`) with no
   strong script anywhere in its formatting context also synthesized `latn`
   instead of shaping under `DFLT` (`0px` / `0` ink).
2. **`shape_glyphs` ignored itemized scripts and RTL reversal dropped scripts**:
   `FontRenderer::shape_text` already itemized code points into `FaceRun`, yet
   `TrueTypeFont::shape_glyphs` discarded those results and re-ran
   `itemize_codepoint_scripts(original)` without outer context, and `shape_text`
   did not reverse `fr.scripts` when reordering `pre_reversed && visual_rtl`
   clusters.
3. **Standalone X9-removed fragments dropped or assigned stale raw levels and
   missing `[dir]` isolation**: On `dir="rtl"` lines (`\u05d0<span>\u200d</span>`),
   `apply_bidi_to_line_impl` originally skipped X9-removed code points
   completely when building visual runs, erasing the fragment (`getClientRects()`
   empty) instead of preserving it with its inherited `script_context`. When
   preserved, reading raw `paragraph.levels[k]` assigned the un-resolved
   explicit `base_level` (`0` in `ltr`, `1` in `rtl`) rather than stopping at
   isolated span boundaries (`synthetic[p]`) or taking the level of the
   following non-removed character (matching Blink/ICU), splitting level-1 RTL
   and level-2 LTR runs around `<span>\u200c</span>` or `<span>\u200d</span>`.
   In addition, HTML elements with `[dir]` (other than `<bdo>`) lacked HTML
   §15.3.5 `unicode-bidi: isolate` and `apply_bidi_to_line_impl` stripped
   synthetic isolate sentinels before L2 reordering and failed to walk nested
   `InlineNode` ancestor wraps, letting standalone joiners inside `<span dir="rtl">`,
   `<span dir="ltr">`, or `<span style="unicode-bidi: isolate">` merge into
   adjacent RTL runs.
4. **Intrinsic sizing (`FloatTableLayout::max_content_width`) and `Canvas2D` run
   splitting**: Both `max_content_width` and `CanvasRenderingContext2D::layout_text`
   shaped separate text fragments/runs without forwarding preceding or following
   strong script context (`DFLT` when no strong script is present).

Phase 1083 resolves all four boundaries without altering direct `shape_glyphs` /
`shape_text(..., 0u)` calls pinned by `977-ignorable-oracle.json`
(`controls-only`), `927-devanagari-script-oracle.json` (`spaced/digit-*-964/965`),
or Phase 1035's `<bdo dir="rtl">` cluster ordering, mending all 10
`--diagnostic-fragments` CLI contracts (`0/10 -> 10/10`), all 526
`977-check-browser-ink.py` Chromium 158 checks, and Canvas2D parity. See
[Phase 1083](../phases/1083-rtl-joiner-script-in-layout-fragment.md).
