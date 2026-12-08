# Phase 918 — Selection.extend moves the focus and keeps the anchor

**Finding:** [`docs/findings/918-a-selection-could-not-extend.md`](../findings/918-a-selection-could-not-extend.md)

Phase 894's selection differential found 461 answers behind one missing
method: `window.getSelection().extend` was `undefined` here and a function in
both references, `extend(text, 2)` threw `TypeError` where both references
move the focus and leave the anchor where it was, and `extend(text, 99)`
threw `TypeError` where both references throw `IndexSizeError` — the answer a
page branches on, so the documented "catch `IndexSizeError` and clamp"
fallback was unreachable. The row (20 of the table) asked for the method, its
argument validation, and its behaviour on an empty selection. This phase
lands those.

## What changed

- `Selection.extend` (`src/js/DomTraversalBindings.cpp`, registered beside
  `setBaseAndExtent`, which it mirrors) takes `(node, offset)` with arity 2:
  the Node argument converts first — not a Node, `null` or a missing offset
  is `TypeError`, before anything else is looked at; an empty selection
  throws `InvalidStateError`; an offset past the node's length throws
  `IndexSizeError`, the same refusal `collapse` and `setBaseAndExtent` give;
  and a valid call keeps the anchor (the range's start) and moves the focus
  to `(node, offset)`, storing start and end in order — a focus landing
  before the anchor swaps them, exactly as `setBaseAndExtent` normalises.
  Which end then *reads* as the anchor of such a backwards selection is the
  direction model's (row 21, #911), not this method's; the range is right,
  as it is for `setBaseAndExtent` backwards today.
- The empty-selection answer follows the specification and both references,
  not the row's guess: the Selection API's `extend()` steps say
  `InvalidStateError`, and jsdom's `Selection-impl.js` and Chromium's
  `DomSelection::extend` both throw it (read on 8 December 2026). The row's
  parenthetical `TypeError` was wrong — `TypeError` is what this engine used
  to throw for *every* `extend` call, the missing method's answer.
- `tests/computed/selection-ledger.txt` falls from **632** disagreements to
  **171**: every `extend` answer the lane graded now agrees with both
  references, and the171 left are the direction model's (row 21), untouched.

## The suite

`tests/suites/918-a-selection-extends-without-moving-its-anchor.cpp` pins
the interface (`typeof extend` is `function`, `length` 2), the empty
selection's `InvalidStateError`, an extension of a caret — the anchor stays
the caret's point, the focus moves, `toString()` reads the text between
them — `IndexSizeError` on an offset past the end with the selection left
alone, the swapped-range normalisation when the focus lands before the
anchor, a same-point extension staying a caret, and the three `TypeError`s
(not a node, `null`, missing offset) with the node argument converted before
the empty-selection answer would be.

## Checks

```
make test    879 suites (878 on main, this suite the new one)
make diff-selection    200 cases, 4,239 graded answers, 171 disagreements (was 632)
make diff-selection-mutation    200 perturbed, 102 moved, every one reported
python3 tools/computed/diff_selection.py --self-test    5 of 5 controls
python3 tools/ci/check_suites.py    ok, 489 suites
```

## Still open

The direction model: after a backwards `extend` (or a backwards
`setBaseAndExtent`), which end reads as `anchorNode` and `focusNode` —
row 21 of the table, open as #911. The step-1 root check (a node outside
the selection's document aborting the call) is unmeasured and shared with
`setBaseAndExtent` and `collapse`; the finding lists it. The lane's corpus
asks no `extend`-on-empty question; that answer is suite-pinned against the
specification and both references' sources.
