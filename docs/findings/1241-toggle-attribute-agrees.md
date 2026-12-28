# Finding 1241 — toggleAttribute agrees at the collection doors

## What was missing

The Phase 913 collections differential had no `toggleAttribute` question. Its
4,412 clean answers did not establish how a held attribute map, dataset or token
list responds to that method. The task file named that as an open measurement.

## What changed

[Phase 1241](../phases/1241-collections-toggle-attribute.md) appends ten reads and
four deliberate error questions per page on fresh detached elements. The seeded
programme, its fixture and its mutation scopes are preserved by a golden-digest
self-test. A second mutation control makes the engine alone force one toggle to
false; the lane must name the changed answer. No engine edit was necessary.

## Verification

Engine base `82135bd0071bf903c11caf5d8e8bdd0a00abde0e`, jsdom 31.0.0,
Chromium 158.0.0:

- `make diff-collections`: **200 cases, 7,212 graded answers, 0 excluded,
  0 disagreements, 0 unanswered, 0 refusals**; ledger still empty.
- `make collections-selftest`: **10/10** controls pass.
- `make diff-collections-mutation`: the class-token control moves answers on
  **81/200** pages (119 silent); the toggle control moves **200/200** (0 silent).
  Both report every changed answer and nothing outside the mutation's scope.

The 2,800 added answers are fourteen repeated questions, not 2,800 distinct
behaviours. These measurements cover return/value semantics, force/name
conversion, HTML/SVG case, held collection liveness and validation errors.

## Still open

No defect was found in the measured `toggleAttribute` paths. This does not close
the parent task: `HTMLCollection` iteration, `CSSStyleDeclaration` as a
collection, and `FormData`/`FileList`/`DOMRectList` remain unmeasured there.
