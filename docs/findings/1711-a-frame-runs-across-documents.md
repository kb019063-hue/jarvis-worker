# Finding 1711: a frame's callbacks interleave by document, not by asking order

## The mechanism

A browser's rendering steps for one frame run across the documents of the
page: the parent's steps come first, then its iframes' in the order their
frame elements stand in the tree, each document's steps in the order they
were queued. Litebird had one loop and one list: every frame callback,
whichever document asked for it, waited in `m_timers` behind the sequence
number it was given when it was asked for, and the frame took them all in
that order. A parent's callback asked for after an iframe's ran behind the
iframe's; a callback of a frame nested inside another frame ran between
the two of its ancestors'.

The documents are already a tree when the callbacks are asked for: a frame
document's `parent_document()` points at the document its frame element
stands in, and that document keeps its frame elements in tree order
(`register_frame_element`, `live_frame_elements`). So the place of any
callback's document in the tree is computable where the frame is taken —
walk the parent chain, record each hop's index among the parent's frame
elements, and the path (`{}`, `{0}`, `{0, 0}`, …) is a total order that is
the document tree's own: a parent's path is a prefix of its children's,
and siblings compare by their index. Ordering a frame's callbacks by that
path is the browser's order.

## What a suite can and cannot see

The suite (`1711-a-frame-runs-across-documents`) kills the change
deterministically: both subtests ask for their frames in an order that is
not the document tree's (the root asks last, from a zero timeout behind
its frames' scripts), so with the ordering removed the frame runs the
asking order and the order assertions fire. The construction is the whole
of the reading — there is no probabilistic band here, unlike the stamp
grid of finding 1587: the asking order and the tree order differ in every
run, by construction.

What the suite cannot see, and what is left to the mechanism's own
honesty: the ordering is a sort of the frame's callbacks over a path walk,
so its cost is bounded by the frame's depth in the document tree, and a
document whose frame element is gone (or a document a script made, with no
parent) takes the path its walk finds — after the documents above it, which
is the browser's order for a document with no place in the tree.
