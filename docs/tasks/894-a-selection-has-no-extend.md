# A selection has no `extend()`

**~~A selection has no `extend()`~~** **Done in Phase 918**
([phase](../phases/918-selection-extend-moves-the-focus.md),
[finding](../findings/918-a-selection-could-not-extend.md)): `Selection.extend`
exists beside `setBaseAndExtent` — it converts the Node argument (`TypeError`),
refuses an empty selection (`InvalidStateError`, as the Selection API and both
references do; the row's guess of `TypeError` was wrong), refuses an offset
past the end (`IndexSizeError`), and moves the focus while the anchor (the
range's start) stays, storing the range in order the way `setBaseAndExtent`
does. The lane's ledger fell 632 → 171: every one of the 461 extend answers
Phase 894 counted now agrees with both references.

**Still open:** which end reads as `anchorNode`/`focusNode` after a backwards
extend — the direction model, row 21 of the table (open as #911); and the
step-1 root check (a node outside the selection's document aborting the
call), unmeasured and shared with `setBaseAndExtent` and `collapse`.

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
