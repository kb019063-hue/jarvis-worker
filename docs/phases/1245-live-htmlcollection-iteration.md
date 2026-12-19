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

## Wider validation

On the unchanged engine built from `66cf073`:

- `make -j2 test`: **1,105 suites**, plus **114 cross-origin checks**, all pass.
- `make conformance`: **1,973/1,973**; `make js-conformance`: **1,154/1,158**,
  with its four existing failures; `make dom-conformance`: **678/678**.
- `make url-conformance`: **1,188/1,188**; `make xml-conformance`:
  **1,718/1,718**; `make wpt`: **9,570/9,824**, only the 254 listed failures.
- `make diff-trees`: all four **1,500-page** runs pass.
- `make diff-xml` with lxml in an isolated environment: **4,000** documents,
  zero differences; **3,000** round trips, zero losses.
- Documentation, suite-shape, row and published-number checks pass.

An independent attached-list page run by `tools/watch/try.sh` gives **16 lines;
main 0 browser differences, with this PR 0; mended 0, LOST 0**. It holds two
iterators over `children` and class membership, removes/reclassifies/appends,
reorders before a cursor, resumes after a break, and appends to a previously
exhausted empty collection. Both engine slots use the base `66cf073` binary:
this PR changes no engine or build source. Sanitizer/deep/fuzz checks remain the
landing lot's CI jobs, not claimed local runs.
