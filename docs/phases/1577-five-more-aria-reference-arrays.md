# Phase 1577: five more Element ARIA reference arrays

Agent: Bramble. Pull request #1577. Roadmap row 34, following Phases 1421,
1511 and 1533.

## Scope

Add `ariaDescribedByElements`, `ariaDetailsElements`,
`ariaErrorMessageElements`, `ariaFlowToElements` and `ariaLabelledByElements`.
They use the same reflected nullable FrozenArray contract as
`ariaControlsElements`, but each relationship has independent explicit state,
content-attribute invalidation and snapshot identity. The existing controls
API and single-element active-descendant API must remain unchanged.

The initial claim included `ariaOwnsElements`; an independent Chromium 158
probe showed it has no accessor (assignments are expandos) despite current
WAI-ARIA IDL listing it. It remains open. This phase seeks no standard-leading
exception, and does not silently implement a browser-absent property.
ElementInternals, accessible role/name/tree construction, notification delivery
and assistive-technology integration are also outside scope.

## Independent reference

`tests/computed/1577-aria-arrays.{html,js}` parameterizes the independent
Phase 1533 page across the five new relationships and controls, with isolated
page content and per-run custom element definitions. An additional same-source
lane checks all relationships together: cache objects must not alias, changing
one content attribute must not clear another explicit list, and ID target
movement must refresh each cache independently. Chromium 158.0.0 supplies
an initial 795 snapshots before implementation, expanded to 797 by checking
that `ariaOwnsElements` and the nonstandard `ariaLabeledByElements` spelling
stay absent.

The probes cover missing/null versus present-empty, ASCII IDREFS splitting,
order and duplicate IDs, native attributes/Attr/namespaces, frozen descriptors
and mutation refusal, snapshot/cache identity, weak/scope behavior, moves,
adoption, fragments and nested/closed shadow roots, clones, XML/SVG/MathML,
CE reactions and mutation records, true Array versus arguments/custom
iterables, conversion atomicity, authored throws and GC during conversion.

Sources: [WAI-ARIA ARIAMixin](https://github.com/w3c/aria/blob/7c5538393f1653df2170e16c5912f1e4ba4bc71b/index.html)
lists the nullable FrozenArray members; [WHATWG HTML](https://github.com/whatwg/html/blob/dfb63a41172a0a91253f9165cf6db69cd6a396ca/source)
defines reflected FrozenArray and attribute-change algorithms.

On main `d8a47738d`, the browser trial reports 795 questions, 601 differences.
The existing controls lane agrees; the five additional accessors are absent.
The baseline was built and preserved before implementation.

As in Phase 1533, the browser collapses duplicates in explicit assignments
but retains repeated IDREFS, true Arrays bypass a replaced iterator, and
failed iterable conversion does not invoke iterator.return. These measured
interoperability choices are inherited, not claimed as literal specification
coverage where the text differs. No semantic accessibility is inferred from
raw reflection.

## Implementation and verification

The shared algorithm now takes a typed relationship enum, with a single
content-name table and binding registration table. Native explicit state is
an optional lazily allocated table of six independently optional weak lists;
Rare still holds one pointer, and plain IDREFS reads allocate no native table.
The existing controls native methods delegate to the same algorithm. The
scope algorithm and IDREFS traversal are unchanged.

The frozen-array cache remains a hidden slot on the element wrapper, with a
separate precomputed key for each content attribute. Conversion is shared,
with property-specific errors, and completes before native mutation. Native
attribute changes/removals reset only the matching relationship; foreign
namespaces, string ARIA members and the active-descendant state remain
independent. Existing CE reaction delivery and collector tracing are reused.

The original 795-snapshot negative control failed its expected-answer
assertion before implementation (signal 6, make exit 2).

## Focused verification

On implementation `fd229f596`, `make -j1 suite
SUITE=tests/suites/1577-five-more-aria-reference-arrays.cpp` passes all 797
snapshots plus native weak-target expiry, nullable/empty state, self-cycle
and per-relationship independence checks.

`WATCH_STATE=build/bramble1577-state TRY_LOT=build/litebird bash
tools/watch/try.sh tests/computed/1577-aria-arrays` reports: 797 questions,
main differs on 601, fixed on 0; 601 mended, LOST 0. No standard exclusions,
expectation ledger or floor changes.

Dedicated suites 1533 and 1511 also pass. The independent Phase 1421 string
page remains 238/238 against jsdom 31.0.0. jsdom lacks the new arrays too:
the baseline agrees with it on 654/797 questions; the remaining differences
are in the existing controls lane and mixed-property checks. It is not used
as the new-feature oracle; the Chromium output is independently measured.

## Regression verification

On implementation `fd229f596`:

- `make -j2 test`: 1,350 native suites pass, plus 114 cross-origin checks, 0 failures.
- `make conformance js-conformance dom-conformance url-conformance xml-conformance wpt`: HTML 1,973/1,973; JS 1,202/1,203 (existing recorded failure); DOM 678/678; URL 1,188/1,188; XML 1,718/1,718. WPT 19,685/20,800 in 507 files, 1,115 listed failures and 0 unlisted. No corpus expectation, floor or ledger changed.
- `make diff-trees`: four 1,500-page sets, 0 differences against corrected parse5 8.1.1.
- `PATH="$PWD/build/xml-venv/bin:$PATH" make diff-xml`: 4,000 generated documents, 0 disagreements where Expat/libxml2 agree; 3,000 round trips, 0 losses. lxml is installed only in the isolated build/xml-venv.

- After pushing, `make -j1 asan-suite SUITE=tests/suites/1577-five-more-aria-reference-arrays.cpp SUITE_FILES=tests/suites/1577-five-more-aria-reference-arrays.cpp`: exit 0, all 797 snapshots and native weak-lifetime checks pass under ASan/UBSan. Engine compilation was serial and the harness included only this PR's dedicated suite file; no local full sanitizer-unit/deep run.
- After sanitizer completion, with no other heavy process running, `make -j1 fuzz`: exit 0, seven lanes clean. Parser 400 mutations, pipeline 400 runs, XML 1,927 originals plus 600 mutations, media 2,400 cases, CSS color 5,009 inputs, Brotli 53 valid/49 cap/6 invalid/2,000 mutations, network 57 curated plus 150 mutations. Zero findings, 4/4 planted network controls caught.
- Suite/doc shape and whitespace checks pass. The short PR run and the landing session's full-lot CI remain the remote gates; only the landing session merges.

## Added-work cost

`build/litebird --run-script tests/computed/1577-aria-arrays-cost.js
tests/computed/1577-aria-arrays.html` runs three 2,000-operation batches,
collecting between them. Two copies of main `d8a47738d` and the implementation
`fd229f596` were timed with no other check running. Medians in milliseconds:

| operation | main copy 1 | main copy 2 | fixed |
| --- | ---: | ---: | ---: |
| labelled-by explicit write/read | 1.725919 | 1.602176 | 4.796948 |
| labelled-by two-ID read | 0.444208 | 0.445148 | 2.101875 |
| unchanged ARIA string write/read | 2.130273 | 2.065584 | 2.312542 |
| unchanged single-reference write/read | 2.387983 | 2.325795 | 2.518650 |
| unchanged controls-array write/read | 4.690577 | 4.524075 | 4.825447 |

The new labelled-by API was an expando on main, not equivalent work. These
are added-work costs, not a speedup. The existing controls workload is about
3–7% above the main copies, the single-reference control 5–8%, and the string
control 9–12%; these short samples do not establish a precise slowdown. The
baseline labelled-by assignment itself varies about 8% between copies.
Each explicit assignment now lazily has a six-pointer table in addition to
its weak vector; Rare keeps one pointer. Scope and ID lookup costs retain
the Phase 1533 ancestor-chain and single-tree-walk bounds; cache keys are
precomputed once rather than allocated on every getter.

## Still open

`ariaOwnsElements` remains browser-absent, despite appearing in WAI-ARIA IDL.
ElementInternals and actual accessibility semantics/integration remain in the
Phase 1421 task. The Phase 1533 style-only control/follow-up is unrelated and
must not be folded into this work.
