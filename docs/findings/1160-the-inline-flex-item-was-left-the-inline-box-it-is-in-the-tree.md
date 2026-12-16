# The inline flex item was left the inline box it is in the tree

**Finding 1160, Phase 1160.** The row
[An inline element that is a flex item has no rectangle](../tasks/980-an-inline-element-that-is-a-flex-item-has-no-rectangle.md)
was two answers short of the browser, and both had one cause.

An inline box in this engine is laid out only as the fragments of the line
boxes of an inline formatting context. The inline element child of a flex or
grid container was left exactly that — an `InlineNode` box, as the tree
builds it — in a container's children list that `normalize_flex_children`
and `normalize_grid_children` deliberately did not touch ("an inline element
child is left as the item it was"). But a flex item is in *no* line: the
container is a block-level container whose items are laid out as boxes, so
the inline item was never placed, never given a fragment, and never reached
the geometry pass that registers an element's boxes with its DOM element.
`getBoundingClientRect` answered `0 0 0 0`, `offsetWidth` and `offsetHeight`
answered 0, `getClientRects()` answered nothing — while the *same* element
with `display: block` written on it, or a `div` in the same place, had the
browser's rectangle, because those are `BlockNode` boxes and the flex layout
positions them. Chromium 158 blockifies an item (CSS Display 3 §2.7, CSS
Flexbox 1 §4, CSS Grid 1 §4): the `span` of `nav { display: flex }` is a
block-level item with its own style, 24px high where its padding and border
make it so, standing beside the container's other items.

The second answer rode on the first: the computed `display` read path
(`DomStyleBindings.cpp`) blockifies an out-of-flow box, a floated box and a
*generated* box that is an item — its comment said so and left the element
case out — so a `span` flex item read `inline` where the browser reads
`block`. Once the layout makes the item a block, the read path's same rule
extends to it: an element child of a flex or grid container blockifies, as
the out-of-flow branch above it already does for the absolute case.

What the fix pointedly does not touch: text runs, which keep their
anonymous-item wrapper; out-of-flow and floated children, which are not
items; an element whose build was split around block-level descendants
(`split_inline_box_around_blocks` gives one element several boxes, and those
pieces are not items of their own — they stay what they were); the
generated-box path, which had its own blockification since Phase 990; and
suite 990's `x8`/`x9` tolerance pins, which were written as `h=>24` and
`h=>61` because `main` answered 24.5 and 61.5 where Chromium 158 answers
exactly 24 and 61 — this phase makes the engine's answers exact, and the
pins now hold the browser's numbers.
