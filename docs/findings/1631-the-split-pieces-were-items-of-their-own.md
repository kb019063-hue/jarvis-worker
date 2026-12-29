# Finding 1631 — the split pieces were items of their own

**Phase 1631.** `split_inline_box_around_blocks` in
`src/layout/LayoutTree.cpp` implements CSS 2.1 §9.2.1.1 for a normal block
container: an inline element with a block-level child is stood as clones of
its inline box for the runs beside the block, with the block itself lifted
among them. In a block that is right — the runs are line boxes and the
block stacks between them.

Phase 1276 (row 85) blockified an inline element child of a flex or grid
container, but only when the element's inline box was its only box among
the container's children (`inline_box_is_its_element_only_box`). A split
element's pieces failed that test by construction, so each piece and each
lifted block went through the item walk alone: in a flex row they stood
side by side like three children, and the container took the height of the
tallest piece (30px for `<span>before<div style="height:30px">in</div>after</span>`
in a 12px line) instead of the item's stacked height (54px). The DOM says
there is one child of the container — the span — and CSS Display 3 §2.7
blockifies it; the split is a tree-building artifact of §9.2.1.1, not
three children.

The tell that a run of container children is one split element, and not
three children that happen to stand in a row, is in the DOM: the pieces'
node is the element, and a lifted block's node is its descendant, while a
genuine block child's parent is the container itself
(`split_item_element`). Phase 1631 gathers exactly those runs — ones
holding an inline piece, whose style the item takes — into the one
blockified item, and leaves the separate-children row (measured unchanged:
`78.27 × 30`) alone. A split element with no inline piece has no box in the
tree carrying its style, so it is not gathered yet; see the phase.
