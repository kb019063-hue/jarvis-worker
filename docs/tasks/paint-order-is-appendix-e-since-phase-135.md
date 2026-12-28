# Paint order is Appendix E since Phase 135

**Paint order is Appendix E since Phase 135** (`docs/phases/135-paint-order-is-appendix-e.md`, finding 140): the row above was added by Phase 122 because `DisplayList::build_recursive` painted in document order, so a float came out under the background of the block after it and a transformed element under a later sibling's ink. `src/render/PaintCommand.cpp` now walks the seven steps of CSS 2.1 Appendix E — own chrome and ink, negative `z-index` stacking contexts, in-flow block backgrounds, floats, inline content, then the box's own stacking contexts ascending by `z-index` — with one function per step (`paint_atom`, `paint_block_backgrounds`, `paint_floats`, `paint_inline_contents`, `paint_stacking_contexts`).

**Still open:** a box that clips or establishes a stacking context is painted as one atom, because a flat display list cannot interleave two phases across a clip push/pop, so phases are honoured inside such a box and not across it (finding 140 §4); `inline-block`/`inline-table` internal phases are not separated from their parent's; negative `z-index` is hoisted to the nearest atom rather than the nearest stacking context; `overflow: auto` still scrolls the viewport. The engine's own suite found the one regression (`canvas2d_and_html_paint_arabic_cursive_and_contextual_glyphs` counted two identical `DrawText` commands), and the pixel oracle printed `FIXED` against the float page the moment it started passing

## Files

`src/render/PaintCommand.cpp`, `tests/render/reftests.json`

## Described in

`docs/phases/135-paint-order-is-appendix-e.md`, `docs/findings/140-the-display-list-had-no-phases.md`

## Note

Done. The four remaining `known_failure` pages are the cross-axis row and the rounded clip
