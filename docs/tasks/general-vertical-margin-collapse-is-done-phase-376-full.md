# General vertical margin collapse is done (Phase 376); full root layout box and non-gradient `background-image` remain open.

**General vertical margin collapse is done (Phase 376); full root layout box and non-gradient `background-image` remain open.** Phase 152 positioned the body and handled a limited nonempty first-child top-margin chain; Phase 166 made HTML root margins move the body even though the root still has no full layout box.

**Phase 170** (`docs/phases/170-canvas-background-from-the-root.md`, finding 175) propagates a solid root/body color to the canvas, including alpha, scrolling and transparent iframes.

**Phase 190** (`docs/phases/190-display-contents-has-no-box.md`, finding 194) implements `display:contents` — the element makes no box and its children splice into the parent with the parent's style — and closes the row's one **regression**: a boxless body no longer colours the canvas, because the canvas source must now own a box. A `display:contents` flex/grid child and a spliced table are implemented but unmeasured against Chromium.

**Phase 238** cleared `inline_body_honors_its_default_horizontal_margin` and **Phase 264** (`docs/phases/264-css-table-columns-pre-visibility-opacity-and-gradients.md`, finding 268) cleared the four remaining paint/style entries (`hidden_body_children_do_not_paint_but_canvas_does`, `inline_body_under_a_translucent_inline_child`, `root_opacity_applies_to_the_document_paint`, `root_background_image_blocks_body_propagation`).

**Phase 376** ([`docs/phases/376-general-vertical-margin-collapse.md`](docs/phases/376-general-vertical-margin-collapse.md), [finding 376](docs/findings/376-margins-did-not-collapse.md)) replaces the Phase 152 post-hoc `top_chain` shortcut with general CSS 2.1 §8.3.1 & §9.5.2 vertical margin collapse inside `LayoutBox::layout_block()` via a two-component `MarginStrut { positive, negative }` (sibling, self-collapsing empty blocks and empty-IFC blocks, parent-top and parent-bottom collapse, BFC/flex/grid/border/padding/`height`/`min-height`/`max-height` barriers, and float/clearance interactions), removing `known_failure` from `an_empty_first_block_collapses_with_the_following_margin`: the 41-page body corpus (131 independently Chromium-verified assertions) now stands at **41/41 passing (0 known failures)** and all 30 Chromium-derived geometry cases plus `tests/suites/376-css-vertical-margin-collapse.cpp` pass (`442/442` engine suites). Still open: full `<html>` root layout box and non-linear-gradient `background-image` (`url()`, `radial-gradient()`, `background-size`/`position`/`repeat`).

## Files

`include/litebird/layout/LayoutBox.hpp`, `src/layout/LayoutTree.cpp`, `src/layout/LayoutBox.cpp`, `src/render/PaintCommand.cpp`, `include/litebird/css/StyleResolver.hpp`

## Described in

Phase 152 / finding 157; Phase 166 / finding 171; Phase 170 / finding 175; Phase 264 / finding 268; Phase 376 / finding 376

## Note

Treat full root layout and non-gradient background images as separable work. Preserve all 41/41 body-origin reftests (131 assertions) and `sizeof(LayoutBox) < 400`. The UA body-white normalizer in the resolver header should be removed together with the original declaration once `src/css/StyleResolver.cpp` is no longer claimed
