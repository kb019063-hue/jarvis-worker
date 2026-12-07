# An `Attr` may be a range's boundary, and this engine refuses it

**An `Attr` may be a range's boundary** since Phase 859 ([phase](../phases/859-a-range-named-by-two-boundary-points.md), [finding](../findings/859-which-node-a-range-s-boundary-may-be-in.md)): Phase 859 built the `Range` differential — 200 pages, 5,402 answers, graded only where jsdom 31.0.0 and Chromium 158.0.0 agree — and found 4,639 answers agreeing to the character and 763 disagreeing, all of them one refusal read six ways.

DOM §5.2.2 (*set the start or end*) refuses exactly one node kind: a **doctype**. An `Attr` passes that check, and the offset is then validated against the node's own children — of which an `Attr` has none, so offset 0 is a point inside it and offset 1 is an `IndexSizeError`. Both references do that: `r.setStart(el.attributes.getNamedItem('id'), 0)` sets the point, `r.startContainer` then reads the `Attr` itself (`nodeName 'id'`, `nodeType 2`, offset 0), a range from there to a text node reads `''` and collapses at the text point, and `commonAncestorContainer` is in the tree the other end was reset into.

**Fixed in Phase 877** ([phase](../phases/877-attr-boundary-points-in-range.md), [finding](../findings/877-attr-boundary-points-in-range.md)): a Range boundary now retains the Attr object as its container, validates its only valid offset (0), and preserves the doctype refusal. Attr and ordinary tree nodes keep their distinct roots: when the other endpoint is set in a detached tree, the Range re-roots there as the references do. The detached-node comparisons are now explicit cases in the differential.

## Verification

`make diff-ranges` now reports **200 cases, 5,402 graded answers, 0 excluded, 0 disagreements, 0 unanswered, 0 refusals**; the ledger has 0 disagreement lines. `make -j2 suite SUITE=tests/suites/877-an-attr-may-be-a-range-boundary.cpp` passes the standalone regression suite.

**Still open:** no acceptance criterion remains for this task. Range behavior outside this differential and Selection/StaticRange behavior are separate work.

## Files

`src/js/DomTraversalBindings.cpp` (Range boundary representation, validation, and consumers), `tools/computed/ranges.py` and `tests/computed/ranges-ledger.txt` (detached-root cases and the resolved differential debt), `tests/suites/877-an-attr-may-be-a-range-boundary.cpp` (standalone regression).

## Described in

DOM §5.2.2 (set the start or end), §5.2.1 (boundary points), §5.2.6 (compare), [Finding 859](../findings/859-which-node-a-range-s-boundary-may-be-in.md) (the cause), [Phase 877](../phases/877-attr-boundary-points-in-range.md) (the fix and measurement).

## Note

`Attributes` indexing, `item()`, `length`, `nodeType` and `nodeName` already agreed; the original mismatch began when Range argument conversion required `dom_node`, although Attr is represented by an `AttrState` object. The fix keeps Attr's object identity instead of making Attr a tree `Node` in the engine.
