# Phase 1804: ElementInternals active-descendant default

## Bounded claim

Continues ROADMAP row 34 / task 1421 after Phase 1638 landed. This phase
claims only `ElementInternals.ariaActiveDescendantElement`, not the existing
Element accessor, array-valued defaults, forms/validity/labels, custom states,
computed accessibility or platform notifications. Claim check passes on
`d7b3707`, with unchanged-main source `01681e5b8a10eaee19db07d944896bc3eae82234`.

## Standard and independent oracle (in progress)

Pinned WHATWG HTML commit `09c765153e099e156b66be085419cfd3e2afc6fa`, source
blob `a070b1c7fad796bc6d71d560cd5f164c8569a784`:
[reflection](https://github.com/whatwg/html/blob/09c765153e099e156b66be085419cfd3e2afc6fa/source).
The Element-or-null reflection algorithm describes a weak explicit element,
initially null, the reflected target's scope checks, and separate internal
content-attribute-map operations for ElementInternals. The normal Element
attribute must not be used as the internals default's backing store.

Pinned WAI-ARIA commit `7c5538393f1653df2170e16c5912f1e4ba4bc71b`:
[ARIAMixin](https://github.com/w3c/aria/blob/7c5538393f1653df2170e16c5912f1e4ba4bc71b/index.html).
The member has nullable Element type, not string conversion.

A dedicated independent page, `tests/computed/1804-internals-active-descendant.{html,js}`,
asks about accessor metadata and brands, invalid setter atomicity, null and
undefined, host/default independence and mutation records, clone isolation,
shadow/disconnected/document moves, SVG/MathML and existing defaults/privacy.
Its Chromium and jsdom results are pending; no expected output is taken from
this engine, and browser/spec scope differences must be investigated rather
than silently equated. No production code changed yet.

An unchanged-main normal CLI build is in progress. Two identical baseline
copies will be kept for the actual three-way trial and noise-controlled cost
comparison. No new threshold, allocator, timeout or suite-policy change.

## Verification safety

The known combined sanitizer-unit compilation headroom defect is recorded in
[the Phase 1638 task](../tasks/1638-own-sanitizer-suite-build-exhausts-sandbox-headroom.md).
Do not repeat that near-limit compilation or introduce a manual sanitizer
unit harness. Full sanitizer/deep verification belongs to the existing full
landing CI environment, which verified Phase 1638 before its merge. Normal
focused suites, conformance/differential targets and exclusive permitted fuzz
are planned for this phase. Nothing pending is a pass or a readiness claim.

## Independent measurements before implementation

The unchanged-main CLI build completes. Both baseline copies have SHA256
`231bee2136a78d5065ecabb86301ff1ca4b7b210c1ddc89c7c1948723e0269d7`.
Fresh Chromium 158 supplies **105 snapshots**; unchanged main differs on
**95**. The expected native snapshots are copied from that browser output,
not computed by this engine. The initial page had 98 snapshots before proxy,
prototype-forgery and XML-element cases were added and remeasured.

jsdom 31.0.0 lacks this accessor too. The initial 98-line before comparison
has 53 equal lines, with differences also due to jsdom lacking Element's
existing reference accessor. It is not an oracle for this new feature; no
"jsdom agreement" is claimed from ordinary expando behavior.

### Explicit scope-policy discrepancy, not standards agreement

Chromium 158 returns the assigned default unchanged across disconnection,
adoption, foreign documents and open/closed shadow trees. In contrast,
published HTML's shared Element-reference reflection algorithm filters by
scope. This is an existing unresolved upstream question:
[HTML issue 8544](https://github.com/whatwg/html/issues/8544), and
[open, unmerged draft PR 8932](https://github.com/whatwg/html/pull/8932).
The proposal would admit more shadow scopes but still require matching
shadow-including roots; it does **not** describe Chromium's fully unfiltered
getter either. Do not describe the three policies as equivalent.

Inspected independent WPT sources at upstream commit
`cd125d3e76cc2db5f67daee8acf529c8ac03ef6d`:
`custom-elements/element-internals-aria-element-reflection.html` (blob
`27ffb3880dac21f051a7bbc4be46fc09c83d7aa7`) and
`element-internals-aria-element-reflection-shadow-including-root.tentative.html`
(blob `cb3227a13f62d33116bc69e023ff38eb7a326260`). The tentative file expressly
expects null after disconnection, contrary to the measured Chromium getter.
These sources were inspected, not run as a WPT conformance result.

This bounded API will implement **typed default storage compatible with the
measured Chromium behavior**, with explicit weak ownership, nullable Element
conversion, receiver branding and host/default isolation. It will not change
Element's existing scope filtering or claim literal completion of the shared
HTML reference-reflection algorithm. Future standards/browser scope-policy
convergence remains open in task 1421. No .standard exception, ledger or
expected-failure change is introduced to hide the discrepancy.

## Implementation and first verified checkpoint

The production delta is confined to `DomObserverBindings.cpp`: one weak
Element slot in `InternalsState`, and correctly named getter/setter functions
on the existing prototype. The setter brands the receiver and accepts only
Element or null/undefined, with no ToString/ToPrimitive conversion; invalid
values leave the old default unchanged. It does not mutate host attributes,
its explicit reference state, or any tree-scope/cache policy. The getter
wraps the weak referent (null after expiry) with existing wrapper identity.
Only the host wrapper remains part of the existing collector-traced state.

The missing-feature native control on unchanged main fails the new snapshot
assertion as intended (make exit 2; core dumps disabled). The first production
patch then matches 104/105 snapshots: the common `Iface::accessor` helper gives
functions the bare property name, unlike Web IDL's get/set prefixes. Corrected
only this new member using the existing named-function/accessor primitives;
no expected output was changed. Three independent pre-existing examples were
measured and saved as a separate [metadata task](../tasks/1804-dom-accessor-functions-omit-get-set-prefixes.md),
not fixed through a global helper change here.

After that correction, exact normal `make -j1 suite SUITE=...` wrappers for
**1804, 1638, 1605 and 1511 all pass**. The 1804 suite includes all 105 browser
snapshots and native checks that a detached default target is not retained,
a collected target reads null, internals still retains its host, and a self
reference does not make a native ownership cycle after the last JS root is
released. No manual sanitizer driver or near-limit sanitizer-unit compile.

The actual three-way browser/main/implementation trial reports:
**105 lines; main differs on 95, implementation on 0; mended 95, LOST 0**.
Implementation CLI SHA256:
`87c5c420f7dfe1867b563f2e7b3116ca8da8ca5cbec7759985dbfa11c06db28c`;
normal test binary:
`23ad899018b8fa022c84d4bc0d4b4528054c43249430e58336eaaf58dddffc51`.

The task paragraph also corrects the old Phase 1638 draft statement: it did
land after full 22-job CI, including both sanitizer-unit halves. Its earlier
causal/headroom tasks are not erased. No README count is touched.

Cost measurements, expanded regression browser pages, normal corpus and
XML/tree differential targets, permitted exclusive fuzz, and final CI are
still pending at this checkpoint. Those are not implied by the focused
native/browser passes; keep draft/WIP.
