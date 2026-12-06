# An `Attr` may be a range's boundary, and this engine refuses it

**An `Attr` may be a range's boundary** since Phase 859 ([phase](docs/phases/859-a-range-named-by-two-boundary-points.md), [finding](docs/findings/859-which-node-a-range-s-boundary-may-be-in.md)): Phase 859 built the `Range` differential — 200 pages, 5,402 answers, graded only where jsdom 31.0.0 and Chromium 158.0.0 agree — and found 4,639 answers agreeing to the character and 763 disagreeing, all of them one refusal read six ways. Nothing is fixed yet.

DOM §5.2.2 (*set the start or end*) refuses exactly one node kind: a **doctype**. An `Attr` passes that check, and the offset is then validated against the node's own children — of which an `Attr` has none, so offset 0 is a point inside it and offset 1 is an `IndexSizeError`. Both references do that: `r.setStart(el.attributes.getNamedItem('id'), 0)` sets the point, `r.startContainer` then reads the `Attr` itself (`nodeName 'id'`, `nodeType 2`, offset 0), a range from there to a text node reads `''` and collapsed at the tree's point, and `commonAncestorContainer` is the element the other end is in.

This engine throws a `TypeError` instead — on `setStart`, on `setEnd`, and on `setEnd(attr, 1)` where the two references throw `IndexSizeError`. So no range can be built in an attribute, and the error is not even the kind the specification names: a page that catches `InvalidNodeTypeError` to tell "not a valid boundary" from "not a node" takes the wrong branch here. It is the third lane in a row to find the engine *stricter* than both references, after Phase 853's two `insertRule` rows. 763 answers; a fix takes all of them at once.

**Still open:** the boundary in an `Attr` — the setter path's node-kind check (doctype only) and its offset validation against the node's children; and, with it, whether a boundary in a node that is not in the tree compares as both references make it compare. A `doctype` boundary, an `Attr` boundary and a detached-node boundary are three answers the lane can hold apart, so the fix wants the `InvalidNodeTypeError` and the `IndexSizeError` measured before and after rather than the `TypeError` alone.

## Files

`src/js/DomTraversalBindings.cpp` (the `Range` setters and their validation), `src/dom/Node.cpp`

## Described in

DOM §5.2.2 (set the start or end), §5.2.1 (boundary points), §5.2.6 (compare), `docs/findings/859-which-node-a-range-s-boundary-may-be-in.md` (the cause)

## Note

`Attributes` indexing, `item()`, `length`, `nodeType` and `nodeName` all agree today, so the node the lane hands the setter is a real `Attr` on both sides; the difference is in the setter's node-kind test and nothing else.
