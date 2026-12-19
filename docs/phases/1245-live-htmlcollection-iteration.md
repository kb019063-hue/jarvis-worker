# Phase 1245 — HTMLCollection iteration across live changes

## What was missing

[The collections task](../tasks/913-the-objects-a-tree-hands-out.md) explicitly
left `HTMLCollection`'s iteration protocol unmeasured. Its live indexed getters
were covered, but that did not show whether an iterator saw later changes or
stayed done once exhausted. At engine base
`66cf073b6e545ded7925c171e9b4c9a46e83a967`, the existing lane passes: 200 cases,
7,212 graded answers, zero exclusions, disagreements, unanswered or refusals.

## What changed

Seventeen fixed read questions are appended after the original seeded and
toggle questions. Each builds its own detached tree with three element children
plus text and comment children. Neither the seeded RNG stream nor the previous
programmes, fixtures or mutation scopes changes. The questions cover:

- `@@iterator` identity with `Array.prototype.values`, descriptor flags, absence
  of extra NodeList-style methods, and iterator/result object shape;
- index order rather than named/expando properties, excluding non-elements;
- `for...of`, resuming an iterator after a break, and `Array.from` with an append
  inside its mapping function;
- appending before the first step and during traversal;
- removing a consumed or an unvisited child, inserting before the numeric
  cursor, replacing an unvisited child, and clearing/refilling the tree;
- independent cursors, permanent completion after an append, and live class/tag
  membership changes as well as the `children` collection.

The mutation command retains its token and toggle controls, then runs a third:
only on the engine's page, snapshot the collection before obtaining the
iterator. An appended child disappears from its answer, and the lane must
report it without changing reports for unrelated questions.

Five new self-tests check iteration-question presence and uniqueness/vocabulary,
a golden digest of the previous 200 seeded-plus-toggle cases after removing only
the new questions, exact mutation scope, detection of the missing child, and
refusal of an iteration question that throws in all three implementations. The
original seeded-only preservation digest remains in place too.

No engine, build, floor or CI job changes. The existing collections targets run
the new measurements. `make diff-collections-write` refreshes only the empty
ledger's summary comment; README's measured score is updated, not its suite count.

## Verification

With the unchanged engine built from `66cf073`, jsdom 31.0.0 and Chromium 158.0.0:

```
python3 tools/computed/diff_collections.py --self-test
self-test: 15 of 15 controls passed

make diff-collections
200 cases, 10612 graded answers, 0 excluded, 0 disagreements, 0 unanswered, 0 refusals
ledger    0 line(s); 0 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact

make diff-collections-mutation
class-token control:
mutation  200 case(s) perturbed; the engine's answer moved in 81, and 119 case(s) moved nothing
ok: every answer the move touched was reported, and nothing else was
toggleAttribute control:
mutation  200 case(s) perturbed; the engine's answer moved in 200, and 0 case(s) moved nothing
ok: every answer the move touched was reported, and nothing else was
HTMLCollection iterator control:
mutation  200 case(s) perturbed; the engine's answer moved in 200, and 0 case(s) moved nothing
ok: every answer the move touched was reported, and nothing else was
```

The additional 3,400 answers are seventeen fixed questions repeated on 200 pages,
not 3,400 distinct semantic behaviours. No engine defect was found.

## Still open

The parent task remains open for `CSSStyleDeclaration` as a collection and
`FormData`/`FileList`/`DOMRectList`. These questions measure ordinary
`HTMLCollection` objects, not every derived interface, cross-realm iterator
borrowing, or custom-element reaction timing.
