# Phase 660: Measure RTL inline atomic-box reordering in pixels

The pixel corpus already measured line breaking for inline replaced content, but left bidi inline-run ordering open. A narrow reproduction uses a 60px RTL inline formatting context containing three 10px colored inline-blocks in logical red/green/blue order. CSS 2.1 §9.2.2 plus the Unicode Bidirectional Algorithm require the visual left-to-right order to be blue/green/red, with the 30px unused inline space at the left.

Added `bidi_rtl_reorders_inline_atomic_boxes` to `tests/render/reftests.json`. Its assertions cover the entire 60×20 content region using flat colors, so they test visual order, inline-start alignment and one-line placement without depending on glyph rasterization or system fonts. Litebird currently right-aligns the boxes but paints red/green/blue in logical order. The test is marked as a known failure rather than accepting the current output as expected pixels.

Verification:
- `make render-conformance`: **73/75** pixel pages match, with the pre-existing AVIF case and this measured bidi defect accounted for; body-origin pages **41/41** and canvas checks **45,016/45,016**.
- `python3 tools/conformance/render_check.py --binary build/litebird --filter bidi_rtl_reorders_inline_atomic_boxes --verbose`: **0/1 matching, 1 known failure accounted for**. The harness's own PNG decoder checks exact RGBA pixels independently of the engine's PNG writer.
- `make test`: **682/682** engine suites and **114/114** cross-origin checks pass.
- `make conformance js-conformance dom-conformance url-conformance xml-conformance wpt diff-trees`: command completed successfully; DOM tree construction **1,973/1,973**, JS **1,153/1,158**, DOM **678/678**, URL **1,188/1,188**, XML **1,718/1,718**, WPT **9,570/9,824** with all 254 existing failures listed; random tree comparisons report zero differences against corrected parse5.
- `make diff-xml`: **0 differences** across 4,000 differential documents and **3,000/3,000** unchanged XML round trips.
- `make fuzz`: pass; HTML/layout and XML mutations reported zero findings, 2,400 media cases passed, and color/Brotli checks passed.
- `python3 tools/ci/check_docs.py`, `check_rows.py`, `check_numbers.py`, and `git diff --check`: pass.

Still open: implement CSS bidi visual reordering for inline atomic items, then remove the known-failure marker only once this exact reference passes. This case does not measure mixed-direction text glyph shaping, nested embeddings/isolates, or bidi interactions with line wrapping; those remain separate coverage gaps.
