# A walk of a tree, two objects, by three implementations

**A walk of a tree** since Phase 881 ([phase](docs/phases/881-a-walk-of-a-tree-two-objects.md), [finding](docs/findings/881-a-walk-of-a-tree.md)): `TreeWalker` and `NodeIterator` are DOM's two ways to walk a subtree — a `whatToShow` bitmask, a filter that accepts, skips or rejects, and a cursor (`currentNode`; `referenceNode` with `pointerBeforeReferenceNode`) — and the object model where a filter's three answers must differ: `FILTER_REJECT` prunes a `TreeWalker`'s subtree and does not prune a `NodeIterator`'s. 200 pages, both objects, every navigation each defines, filters that accept, skip, reject, count their calls, return `1.5`/`'1'`/`true`/nothing, or throw, `whatToShow` values from `0` to `4294967296 + 1`, walks that remove or insert while they walk, and the errors the two factories throw.

A probe of 23 questions found jsdom 31.0.0 and Chromium 158.0.0 agreeing on all 23; twenty more of the awkward kind agreed too, and so did this engine. The run is **4,387 answers graded, 0 excluded, 0 disagreements**: the first lane in this family with nothing to fix, and the ledger stays empty as the floor a future change has to keep.

The lane also found a hazard in its own kind of oracle: a corpus question that is the same exception in all three implementations agrees vacuously. `grading.vacuous()` now fails a run on it, and running it against the other corpora found the shape in Phase 859's range corpus, repaired here too.

**Still open:** nothing in the engine. The lane's own follow-ups are shadow-root and cross-document walks, and `MutationObserver` timing, which is what a walk during mutation would need to be measured properly.

## Files

`tools/computed/walkers.py`, `tools/computed/diff_walkers.py`, `tools/computed/grading.py` (the vacuity check), `tools/computed/ranges.py` (the repaired questions), `tests/computed/walkers-ledger.txt`, `Makefile`, `.github/workflows/ci.yml`

## Described in

DOM §6.1 (`NodeIterator`), §6.2 (`TreeWalker`), §6.3 (the filter and its constants), `docs/phases/881-a-walk-of-a-tree-two-objects.md`

## Note

`make diff-walkers` is the lane against its (empty) ledger; `python3 tools/computed/diff_walkers.py --mutation` is the control that caught the corpus's dead questions, and `--verbose` prints every graded answer with the tree and the question that produced it.
