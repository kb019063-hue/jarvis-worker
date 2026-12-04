# A whitespace-only text node between two inline elements of a block is dropped, so the space is lost (Phase 698, finding 698)

**A whitespace-only text node between two inline elements of a block is dropped, so the space is lost** ([`docs/phases/698-a-space-between-inline-siblings-is-kept.md`](docs/phases/698-a-space-between-inline-siblings-is-kept.md), [finding 698](docs/findings/698-the-space-was-dropped-by-the-block-that-held-it.md)): in `<p><b>Hello</b> <i>world</i></p>` the space between the two elements was not laid out, so the words touched. `build_box` kept an all-whitespace text node as a space only under an inline parent, and `normalize_block_children` dropped every all-whitespace text child of a block. Both rules came in with commit `34826407` (Inline Formatting Context, IFC 2.1, 4 November 2026). Phase 698 keeps the space under any styled parent and lets the block container decide, by the CSS rules for line edges and block boundaries, whether it is a space of the line.

## Files

`src/layout/LayoutTree.cpp`, `tests/suites/698-a-space-between-inline-siblings-is-kept.cpp`

## Described in

[`docs/phases/698-a-space-between-inline-siblings-is-kept.md`](docs/phases/698-a-space-between-inline-siblings-is-kept.md), [`docs/findings/698-the-space-was-dropped-by-the-block-that-held-it.md`](docs/findings/698-the-space-was-dropped-by-the-block-that-held-it.md); CSS 2.1 §9.2.2.1 and §16.6.1
