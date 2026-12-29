# Rust Book chapter title is not centered because an inline-block flex item shrinks to its content

**Rust Book chapter title is not centered because an inline-block flex item shrinks to its content**: `h1.menu-title` uses `display:inline-block; flex:1; text-align:center`. Phase 1554 preserves the width assigned by the flex container so the title is centered between the buttons. The frozen Rust Book navigation gate already passed and is unchanged.

**Still open:** nothing in this title-alignment task. The stray `target` glyph and the other Rust Book visual differences are separate from this correction; the frozen holdout manifests, drivers, captures and evidence were not changed.

## Files

`src/layout/LayoutBox.cpp`, `tests/suites/1554-rust-book-flex-title.cpp`.

## Described in

[Phase 1554](../phases/1554-rust-book-flex-title.md), [finding 1554](../findings/1554-rust-book-flex-title.md), [frozen Rust holdout](../../tools/real_pages/holdout-rerun-2026-12-23/README.md).

## Note

The ordinary `inline-block` and an unstretched flex-column item must still shrink to fit. The historical icon-only Next link is a separate task; its navigation remains passing.
