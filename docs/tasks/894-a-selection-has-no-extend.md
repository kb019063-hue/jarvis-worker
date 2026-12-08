# A selection has no `extend()`

**~~A selection has no `extend()`~~** **Done in Phase 918**
([phase](../phases/918-selection-extend-moves-the-focus.md),
[finding](../findings/918-a-selection-could-not-extend.md)): `Selection.extend`
exists beside `setBaseAndExtent` — it converts the Node argument (`TypeError`),
refuses an empty selection (`InvalidStateError`, as the Selection API and both
references do; the row's guess of `TypeError` was wrong), refuses an offset
past the end (`IndexSizeError`), and moves the focus while the anchor —
`SelectionState::anchor`'s end — stays, storing the range in order and
setting `backwards` the way `setBaseAndExtent` does (Phase 911's direction
model, landed on `main` while this was in flight). The lane's ledger is
empty — 632 → 0: Phase 911 took the 171 backwards answers, and this one
every one of the 461 extend answers Phase 894 counted, all now agreeing
with both references.

**Still open:** the step-1 root check (a node outside the selection's
document aborting the call), unmeasured and shared with `setBaseAndExtent`
and `collapse`; the lane's corpus asks no `extend`-on-empty question (the
suite pins it). The direction model is not open: Phase 911 landed it while
this work was in flight, and `extend` keeps its anchor through it.

## Files

`src/js/DomTraversalBindings.cpp` (the `Selection` object's `extend`),
`tests/suites/918-a-selection-extends-without-moving-its-anchor.cpp`,
`tests/computed/selection-ledger.txt`

## Described in

[`docs/phases/918-selection-extend-moves-the-focus.md`](../phases/918-selection-extend-moves-the-focus.md);
[`docs/findings/918-a-selection-could-not-extend.md`](../findings/918-a-selection-could-not-extend.md);
DOM §5.6 (`Selection`), §5.6.6 (`extend`), §5.6.4 (`setBaseAndExtent`, the
method it mirrors); `docs/findings/894-what-a-selection-keeps.md` (cause 1)

## Note

The row's "TypeError, because there is nothing to extend" was wrong: the
Selection API's `extend()` steps throw `InvalidStateError` on an empty
selection, and jsdom's `Selection-impl.js` and Chromium's
`DomSelection::extend` both spell it that way (read 8 December 2026). The
suite pins it against those sources; the lane's corpus collapses first in
every question and never asks.
