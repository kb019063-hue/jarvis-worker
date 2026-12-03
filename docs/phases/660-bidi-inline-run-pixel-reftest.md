# Phase 660: Measure RTL inline atomic-box reordering in pixels

The pixel corpus already measured line breaking for inline replaced content, but left bidi inline-run ordering open. A narrow reproduction uses a 60px RTL inline formatting context containing three 10px colored inline-blocks in logical red/green/blue order. CSS 2.1 §9.2.2 plus the Unicode Bidirectional Algorithm require the visual left-to-right order to be blue/green/red, with the 30px unused inline space at the left.

Added `bidi_rtl_reorders_inline_atomic_boxes` to `tests/render/reftests.json`. Its assertions cover the entire 60×20 content region using flat colors, so they test visual order, inline-start alignment and one-line placement without depending on glyph rasterization or system fonts. Litebird currently right-aligns the boxes but paints red/green/blue in logical order. The test is marked as a known failure rather than accepting the current output as expected pixels.

Verification: `python3 tools/conformance/render_check.py --binary build/litebird --filter bidi_rtl_reorders_inline_atomic_boxes --verbose` reports **0/1 matching, 1 known failure accounted for**. The harness's own PNG decoder checks exact RGBA pixels independently of the engine's PNG writer.

Still open: implement CSS bidi visual reordering for inline atomic items, then remove the known-failure marker only once this exact reference passes. This case does not measure mixed-direction text glyph shaping, nested embeddings/isolates, or bidi interactions with line wrapping; those remain separate coverage gaps.
