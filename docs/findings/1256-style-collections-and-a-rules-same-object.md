# Finding 1256 — a rule's style collection was not the same object

## What was wrong

`CSSStyleRule.style` made a new CSSStyleDeclaration on each read. Its values
were backed by the same declarations, but its identity was not: a held object
was unequal to the next read and could not serve as a stable WeakMap key.
Both references agree with CSSOM's `[SameObject]` contract.

The probe also found duplicate declarations keep their first index rather than
the winning occurrence's position. The value is correct. That independent
parse-order defect is [a separate task](../tasks/1256-duplicate-declarations-keep-their-first-index.md),
not fixed here or added as debt to the collections lane's empty ledger.

## What changed

[Phase 1256](../phases/1256-a-rule-keeps-its-style-collection.md) caches the style
object on its owning CSSStyleRule through the existing traced slot cache.
A dedicated suite pins identity, live reads/writes, GC and rule insertion/deletion.
Seventeen new isolated questions measure CSSStyleDeclaration as an indexed
collection, and five controls plus an engine-only snapshot mutation protect the
coverage. All old programmes, fixtures and mutation scopes are preserved by
digest controls; no original question was removed.

## Verification

Base `aaa30ff72636cf440bbd431040d009a020de0646`, jsdom 31.0.0, Chromium 158.0.0:

- Expanded collections lane: **14,012 graded answers**, base **200** differences
  (all the rule identity question), fixed **0**; no exclusions/unanswered/refusals.
- Dedicated suite: fails the first identity assertion on base, passes fixed.
- Self-tests: **20/20**; all four mutation controls pass.
- Full unit run: **1,122 suites**, plus **114** cross-origin checks, all pass.
- Existing style API, declarations, rules and computed-style differential lanes
  pass with zero disagreements; plain conformance/tree/XML checks pass.
- Independent browser trial: **17 lines, 8 mended, LOST 0**; one difference
  remains on both engines, the separate duplicate parse-order case.

The added 3,400 answers repeat seventeen questions on 200 pages. They are not
3,400 distinct semantic cases. Getter timing is reported narrowly in the phase,
not as a general engine performance improvement.

## Still open

The duplicate parsing-order task and the parent lane's `FormData`/`FileList`/
`DOMRectList` gaps remain. Computed-style inventories, shorthands, other rule
subclasses and cross-realm/reaction timing are outside this change.
