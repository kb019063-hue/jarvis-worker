# An RTL joiner can lose its script in a layout fragment

**Done in Phase 1083** ([phase](../phases/1083-rtl-joiner-script-in-layout-fragment.md),
[finding](../findings/1083-rtl-joiner-lost-script-across-layout-fragments.md)):
inline formatting context collection (`LayoutBox.cpp`), bidi run splitting
(including HTML `[dir]` `unicode-bidi: isolate` presentational hints in
`StyleResolver.cpp` / `DomStyleBindings.cpp`, nested inline ancestor isolate
wrapping with synthetic isolate sentinels across L2 reordering, and standalone
X9-removed fragments), intrinsic max-content measurement (`FloatTableLayout.cpp`),
paint commands and rasterization (`PaintCommand`, `BitmapRenderer`), and `Canvas2D`
split runs now propagate enclosing strong OpenType script context (defaulting to
OpenType `DFLT` when no strong script exists in the formatting context/canvas
call) through `FontRenderer::shape_text` and
`TrueTypeFont::shape_glyphs(..., pre_itemized_scripts)`.
`977-check-ignorable-render.py --diagnostic-fragments` improves **0/10 → 10/10**,
`977-check-ignorable-render.py` passes **516/516**, `977-check-browser-ink.py`
passes **526/526** (`0 wrong, 0 LOST` against Chromium `158.0.0`), Lander's
`wr`/`wr2`/`iso`/`isoc`/`fr`/`fr3` Chromium `158.0.0` fragment trials pass with **0 LOST**
(`wr`: `763 mended, 0 LOST`, `farther=0`; `wr2`: `3,990 mended, 0 diffs, 0 LOST`;
`iso`: `89 mended, 0 LOST`; `isoc`: `120 mended, 0 LOST`; `fr`: `0 LOST`; `fr3`: `10 mended, 0 LOST`),
`make test` passes **1006/1006** suites + **114/114** cross-origin checks, and
`tests/suites/1083-rtl-joiner-script-in-layout-fragment.cpp` verifies all paths
under release and ASan/UBSan (`22/22` shaping/bidi/cascade/Canvas2D/layout suites
plus `861,948/861,948` `bidi-conformance`).

Previously on `main`, layout could shape a trailing ZWJ separately from its strong
RTL neighbor. A font with a Latin-only `ccmp` substitution for the joiner
then executed that Latin feature, although shaping the complete RTL text
correctly did not.

## Files

`include/litebird/layout/LayoutBox.hpp`, `include/litebird/render/FontRenderer.hpp`,
`include/litebird/render/PaintCommand.hpp`, `src/css/StyleResolver.cpp`,
`src/js/DomStyleBindings.cpp`, `src/layout/LayoutBox.cpp`,
`src/layout/FloatTableLayout.cpp`, `src/render/FontRenderer.cpp`,
`src/render/PaintCommand.cpp`, `src/render/BitmapRenderer.cpp`,
`src/render/Canvas2D.cpp`,
`tests/suites/1083-rtl-joiner-script-in-layout-fragment.cpp`.

## Described in

[Phase 977](../phases/977-default-ignorables-without-space.md),
[Phase 1083](../phases/1083-rtl-joiner-script-in-layout-fragment.md),
[finding 1083](../findings/1083-rtl-joiner-lost-script-across-layout-fragments.md).

## Note

Direct `shape_text`/`shape_glyphs` calls with default `script_context = 0u` keep
the pinned `977-ignorable-oracle.json` (`controls-only`) and
`927-devanagari-script-oracle.json` (`spaced/digit-*-964/965`) contracts. Wider
paragraph/word context for danda and digits remains tracked in
[the danda-context task](927-danda-loses-paragraph-context.md).
