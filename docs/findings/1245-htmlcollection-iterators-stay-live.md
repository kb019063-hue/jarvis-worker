# Finding 1245 — HTMLCollection iterators stay live, then stay done

## What was missing

The collections lane had measured live indexed access, not `HTMLCollection`'s
iteration protocol. Passing its 7,212 previous answers said nothing about a held
iterator across mutation, or whether appending after completion revives it.

## What changed

[Phase 1245](../phases/1245-live-htmlcollection-iteration.md) adds seventeen
questions per page on separate detached trees. They measure iterator identity
and result shape, indexed order, tree and membership changes across numeric
cursors, independent cursors, completion, `for...of` and `Array.from`.

The runner also snapshots one iterator's input on the engine's page only as a
negative control. Five new self-tests protect the new coverage and control,
including a digest preserving all previous seeded-plus-toggle cases. The
original seeded-only digest stays too. No engine change was necessary.

## Verification

Engine base `66cf073b6e545ded7925c171e9b4c9a46e83a967`, jsdom 31.0.0,
Chromium 158.0.0:

- `make diff-collections`: **200 cases, 10,612 graded answers, 0 excluded,
  0 disagreements, 0 unanswered, 0 refusals**; the disagreement ledger stays empty.
- `python3 tools/computed/diff_collections.py --self-test`: **15/15** controls.
- `make diff-collections-mutation`: token control moves **81/200** pages, toggle
  and iterator controls each move **200/200**. All three report every moved
  answer and no unrelated answer.

The new 3,400 answers repeat seventeen questions; they are not 3,400 independent
semantic cases. In the measured paths the iterator re-reads a live collection's
length/indices until completion, and never revives after completion.

## Still open

No defect was found in these iteration paths. The parent task remains open for
`CSSStyleDeclaration` as a collection and `FormData`/`FileList`/`DOMRectList`.
Subclasses, cross-realm borrowing and reaction timing are outside this coverage.
