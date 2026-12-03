# Finding 660: RTL inline atomic boxes retained logical paint order

Litebird's existing pixel tests checked text and inline layout placement but did not compare visual bidi order for inline items. In a 60px `direction: rtl` line, three 10px inline-blocks in logical red, green, blue order should occupy x=50, x=40, x=30 respectively; the remaining 30px is on the left. The measured output right-aligns the run but keeps red, green, blue from left to right.

The new exact-pixel reftest checks the complete colored region and records the standards-required visual order. It is a known failure because the renderer does not yet reorder these atomic inline boxes; current output is not being used as the reference.

Verification: `python3 tools/conformance/render_check.py --binary build/litebird --filter bidi_rtl_reorders_inline_atomic_boxes --verbose` reports **0/1 matching, 1 known failure accounted for**, with pixel equality enforced through the independent PNG decoder.

Still open: implement bidi reordering for inline atomic items and remove the known-failure marker once the expected exact pixels pass. Text shaping in mixed-direction runs and bidi-aware line wrapping are not covered by this finding.
