# Phase 1241 — the collections lane asks toggleAttribute

## What was missing

Task [the objects a tree hands out](../tasks/913-the-objects-a-tree-hands-out.md)
explicitly left `toggleAttribute` unmeasured. A passing existing lane was not
proof of that method's interaction with its attribute map, dataset or token list.
The unchanged engine at base `82135bd0071bf903c11caf5d8e8bdd0a00abde0e`
passes the original lane: 200 cases, 4,412 graded answers, no exclusions,
disagreements, unanswered questions or refusals.

## What changed

`tools/computed/collection_objects.py` appends ten fixed read questions and four
error questions to every case, after the original seeded programme. Each creates
its own detached element, so none changes an old fixture or answer. They measure:

- unforced add/remove and the empty attribute value;
- forced addition/no-op/removal, preserving a non-empty value on a true no-op;
- `undefined`, `null`, false, zero, empty string, NaN, true, one, non-empty string,
  object and array force arguments, both absent and present;
- a name object's string conversion, lowercasing in HTML and case preservation
  on an SVG element;
- held `NamedNodeMap`, `Attr`, `dataset` and `classList` objects across toggles,
  including an Attr's identity/value on a no-op and detachment on removal;
- missing, empty, whitespace-containing and slash-containing names, including
  validation before a false/absent no-op.

The runner's existing mutation command now runs two controls. The original one
renames a class token. The new one changes exactly one toggle call on the
engine's page to force false, leaving both references' code unchanged. The
wrong result must be reported, and unrelated answers must not change reports.

Five new self-tests check presence/uniqueness and vocabulary coverage, a digest
of the complete original 200 cases after removing only the appended questions,
the new mutation's scope, disagreement detection, and vacuous throwing reads.
No engine source, disagreement entry, floor, build target or CI job changes.
`make diff-collections-write` refreshes only the empty ledger's measured-summary
comment so the README score remains checked against a run.
The existing CI collections targets already run the expanded checks.

## Verification

On the engine built from `82135bd` (only Python/docs change in this PR), with
jsdom 31.0.0 and Chromium 158.0.0:

```
make collections-selftest
self-test: 10 of 10 controls passed

make diff-collections
200 cases, 7212 graded answers, 0 excluded, 0 disagreements, 0 unanswered, 0 refusals
ledger    0 line(s); 0 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact

make diff-collections-mutation
class-token control:
mutation  200 case(s) perturbed; the engine's answer moved in 81, and 119 case(s) moved nothing
ok: every answer the move touched was reported, and nothing else was
toggleAttribute control:
mutation  200 case(s) perturbed; the engine's answer moved in 200, and 0 case(s) moved nothing
ok: every answer the move touched was reported, and nothing else was
```

The added 2,800 answers repeat fourteen questions over 200 pages; they are not
2,800 independent semantic cases. The engine needed no fix.

## Still open

The parent row stays open: `HTMLCollection` iteration, `CSSStyleDeclaration` as a
collection, and `FormData`/`FileList`/`DOMRectList` remain lane follow-ups. The
fixed toggle questions cover the behaviours listed above, not the whole DOM
attribute model (such as custom-element reaction timing).

## Wider validation

The unchanged engine also passes `make -j2 test` (1,099 suites and 114
cross-origin checks), `make conformance` (1,973/1,973), `make js-conformance`
(1,154/1,158, with the existing four failures), `make dom-conformance`
(678/678), `make url-conformance` (1,188/1,188), `make xml-conformance`
(1,718/1,718) and `make wpt` (9,570/9,824; only the 254 listed failures).
`make diff-trees` passes all four 1,500-page runs. With lxml installed in an
isolated environment, `make diff-xml` passes 4,000 differential documents with
zero differences and 3,000 round trips with zero losses.

A separate attached-HTML/SVG page, run by `tools/watch/try.sh` against Chromium,
main and this PR, gives **20 lines, main 0 differences, with it 0 differences,
mended 0, LOST 0**. Both engine slots use the binary built from base `82135bd`:
there are no engine/build-source changes in this PR. The page checks held
attribute/dataset/token-list objects, order after a no-op, live collection
state, SVG name case, force conversion and validation before a no-op.
Sanitizer/deep/fuzz runs are left to CI's landing lot, not claimed as local
results; no sanitizer build was made for this Python/corpus-only change.
