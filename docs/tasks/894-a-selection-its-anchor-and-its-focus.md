# A selection, its anchor and its focus, by three implementations

**A selection** since Phase 894 ([phase](docs/phases/894-a-selection-its-anchor-and-its-focus.md), [finding](docs/findings/894-what-a-selection-keeps.md)): `window.getSelection()` is the browser's own range, and the one object model in this family with an **anchor** and a **focus** that need not be in document order. 200 pages of three blocks and two hosts, each answering a selection question of its own — the empty state, `selectAllChildren`, `collapse`, `setBaseAndExtent` forwards and backwards, `extend`, the ranges a selection holds and whether it tracks one, `containsNode`, `collapseToStart`/`End`, `type`'s progression, what `deleteFromDocument` leaves, which methods the interface has, and the errors for an offset past the end and for a second range — graded only where jsdom 31.0.0 and Chromium 158.0.0 agree.

The probe found the two references agreeing on everything but three shapes, and the lane excludes those three rather than pick a side: a selection's `toString()` across a block boundary (jsdom concatenates, Blink writes `\n\n`), `direction` (jsdom has none), and `containsNode(node, true)`. The run is **4,239 answers graded, 0 excluded, 632 disagree** — two causes: `Selection.extend()` does not exist here, and a backwards selection reports its anchor and focus the wrong way round.

**Still open:** both, as rows of their own. The lane's own gaps are `modify()` (Chromium's, absent from jsdom), selections across shadow roots and iframes, and `user-select` behaviour, none of which is an object-model question.

## Files

`tools/computed/selection.py`, `tools/computed/diff_selection.py`, `tests/computed/selection-ledger.txt`, `Makefile`, `.github/workflows/ci.yml`

## Described in

DOM §5.6 (`Selection`), §5.6.1 (the anchor and the focus), §5.6.4 (`setBaseAndExtent`), §5.6.6 (`extend`), `docs/phases/894-a-selection-its-anchor-and-its-focus.md`

## Note

`make diff-selection` is the lane against its ledger; `python3 tools/computed/diff_selection.py --verbose` prints every recorded answer with the shape and the question that produced it. The corpus is 200 cases at seed 1, the ledger may only fall, and `grading.vacuous()` runs here too, so a question that is the same exception in all three implementations fails the run instead of agreeing with itself.
