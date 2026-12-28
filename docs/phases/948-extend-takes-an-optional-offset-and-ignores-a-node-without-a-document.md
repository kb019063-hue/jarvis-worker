# Phase 948 — extend takes an optional offset, refuses a doctype, and ignores a node of no document

**Finding:** [`docs/findings/948-extend-threw-a-typeerror-with-no-offset.md`](../findings/948-extend-threw-a-typeerror-with-no-offset.md)

The row (95 of the table) was what Phase 918 left of `extend()`: four
lines the landing session measured against Chromium 158 on 8 December
2026, on `main` with #918 — `extend(b)` with no offset threw `TypeError`
where both references land the focus at `(b, 0)`, `extend.length` was 2
where both references report 1, a doctype was taken as a boundary point
where both references throw `InvalidNodeTypeError`, and a text node whose
root is not the document moved the focus where both references leave the
selection alone. This phase lands all four.

## What changed

- `Selection.extend` (`src/js/DomTraversalBindings.cpp`, registered
  beside `setBaseAndExtent`, which it mirrors) now takes its offset as an
  optional argument: registered with length 1, missing (or `undefined`)
  reads as 0, so `extend.length` is 1 and `extend(b)` is the same call as
  `extend(b, 0)` — the answer both references give (jsdom 31 and
  Chromium 158, measured 8 December 2026).
- The checks run in the order the references run them, which the probes
  pinned case by case: a node whose root is not the document is
  **ignored before anything else**, even on an empty selection (both
  references return without effect where this engine used to throw
  `InvalidStateError`); only then does an empty selection throw
  `InvalidStateError`; a doctype cannot be a boundary point, so it throws
  **`InvalidNodeTypeError`** before the offset is read (a bad offset on a
  doctype is still the doctype's error in both references); and an offset
  past the node's length is `IndexSizeError`, as it was.
- The root in step 1 is the root **scripts see**: the walk goes through
  `script_parent` (`include/litebird/js/DomBindings.hpp`), not the raw
  `parent()`. This engine keeps a document's doctype out of its child
  list — it has no parent in the raw tree — while `document.doctype.parentNode`
  is the document in both references and here; walking `parent()` alone
  would have read an attached doctype as a node of no document and
  ignored it instead of refusing it. The same walk gives the right answer
  for a text node in a document fragment (root: the fragment, ignored),
  for a detached `<div>`'s text, and for a node in another document
  (Chromium ignores it; the root is that document, not this one).

## Measured

The differential lane did not move: `diff_selection` reports
**0 disagreements of 4,239 graded answers**, `tests/computed/selection-ledger.txt`
exact — the corpus asks `extend` only with an explicit offset and never
names a doctype or a detached node, so every answer it grades was already
right. The four lines are pinned by `tests/suites/948-an-optional-offset-a-doctype-and-a-node-of-no-document.cpp`
(15 answers: the arity, no offset and `undefined` landing at `(b, 0)` with
the anchor kept, the doctype's `InvalidNodeTypeError` with the selection
left alone and the bad-offset order, the detached node ignored with and
without a bad offset, on an empty selection first, and the fragment's
text ignored), and `tests/suites/918-a-selection-extends-without-moving-its-anchor.cpp`
follows the two answers its own expectations changed: the length is 1,
and a missing offset on an empty selection reports the empty selection's
`InvalidStateError` instead of `TypeError`.

## Not here

- `Selection.prototype.modify` is still `undefined` (a function in
  Chromium). jsdom has no `modify` either, so the lane cannot grade it —
  the task file says so in so many words.
- Probing the order also read two neighbouring lines this row does not
  cover: `collapse(document.doctype, 0)` throws `InvalidNodeTypeError`
  in both references and returns here, and `setBaseAndExtent` with a
  doctype throws it in Chromium and not in jsdom (the references
  disagree, so only the `collapse` line is gradeable). Both are written
  down in the finding for whoever measures them next; neither is in this
  phase's scope, which is the four lines of the row.
