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

## Ordinary corpus, regression and cost checks on code 14738ba

All eight unmodified make targets run sequentially, each exits 0:

| Target | Actual result | Seconds |
| --- | --- | ---: |
| conformance | HTML 1973/1973 | 6.663 |
| js-conformance | 1203/1203; everyday 90/90 | 17.311 |
| dom-conformance | 678/678; everyday 68/68 | 2.918 |
| url-conformance | 1188/1188 | 0.178 |
| xml-conformance | 1718/1718 counted; 2585 documents and 261 canonical forms, no crash/timeout | 4.250 |
| wpt | 20328/20856 in 521 files; 528 listed failures, zero unlisted | 30.207 |
| diff-trees | Four 1500-page corrected-parse5 sets, zero differences | 37.030 |
| diff-xml | 4000 documents, zero agreement-rule differences; 3000/3000 round trips | 9.738 |

No scoreboard gain is attributed to this phase by comparing these counts to
an older main: this branch includes the preceding landing lot. No corpus,
floor, ledger or expected-failure entry is changed. The XML archive is the
existing pinned GitHub mirror, SHA256
`f9510b3532926e1b4c2e54855b021e4b8a66ec98a5337dcf4ff07e8a41968deb`;
libxml2 reference is ignored `build/python-deps/lxml` 6.0.2. No dependency
manifest or generated corpus is committed.

Fresh `tools/watch/try.sh` regression pages, each with a fresh Chromium
oracle and both baseline and changed binaries: 1511 (95), 1533 (130), 1577
(797), 1605 (545), 1638 (66). All **1633 snapshots** agree with Chromium on
both binaries, no mended or LOST line. The original 1421 page also compares
**238/238 equal with jsdom 31**; unlike the new-member comparison, this is a
supported, unchanged API on both implementations.

`1804-internals-active-descendant-cost.js` runs three short batches of 2000
pairs per workload, with `gc()` between batches. Run exclusively, first on
the two identical baseline binary copies, then the implementation; median
milliseconds copied from the logs:

| Workload | Main copy 1 | Identical main copy 2 | Implementation |
| --- | ---: | ---: | ---: |
| Internals default write/read | 1.285 | 1.295 | 2.020 |
| Unchanged host Element reference control | 3.085 | 3.035 | 2.940 |
| Unchanged internals string control | 1.890 | 2.115 | 1.910 |

Main's new property is only an expando, so its default pair is **not equivalent
work**: the implementation adds branding, typed conversion, weak assignment
and native wrapper lookup. The observed added batch time is about 0.7 ms per
2000 pairs, not a speedup claim. Baseline string-control medians alone differ
by about 12%; implementation is inside that observed control range. These
small windows are a bounded added-cost observation, not a statistical proof
of unaffected performance in every process history.

Only `make -j1 asan-build` (CLI, ASAN_BUILD_ALSO empty) is now building,
after the implementation push. No other heavy operation or timing runs
beside it. Exclusive fuzz and final CI remain pending. The known combined
unit-translation-unit headroom failure is not retried or called a pass.

## Sanitizer CLI evidence and full normal native failure

On the same implementation, serial normal `make -j1 asan-build` completes,
without compiling `test_suite.cpp`. Then exclusive `make -j1 asan-fuzz`
completes with exit 0, all seven existing parts:

- Parser: 400 mutations, zero findings.
- Pipeline: 400 runs, zero findings.
- XML: 1927 originals and 600 mutations of the 3074-document pool,
  zero findings; 1554 parsed originals round-trip identically.
- Media: JPEG/GIF/WebP/SVG 600 cases each, all 2400 clean.
- CSS color: 5009 inputs, 1122 valid / 3887 rejected, zero crashes.
- Brotli: existing sanitizer target's skip-node mode, 11 valid,
  8 bomb-cap, 6 invalid and 2000 mutations clean. Do not report the larger
  Node-compressed set as run.
- Network: 57 curated plus 150 mutations, zero findings / zero KNOWN;
  all four planted controls caught.

The sanitizer **CLI** separately runs the new page: all 105 Chromium
snapshots match and stderr is empty. Binary SHA256
`d89dc4bfc2565ddbdd78da0184f9f6ed482e31efda674b3de95a49ea7ba54f6b`.
This is not sanitizer-unit/native lifetime coverage: the own native suite's
combined sanitizer test translation unit remains uncompiled locally because
of the existing headroom defect. Full sanitizer-unit/deep coverage is still
required from the established larger CI landing environment.

After fuzz finishes, exclusive normal `make -j1 test` **fails**: unchanged
906's two-rule window is 243.498 ms / 200 ms (control 2.12969 ms, scale 1),
after 1033 PASSED markers / 1034 started tests. Make exits 2; the target's
later cross-origin checks did not run. The single isolated unchanged 906
wrapper then passes, including the 2-rule window at 4.5517 ms / 506.7 ms
(control 25.335 ms, scale 2.5335). This is not proof of harmless runner noise
or a causal exoneration of this branch. Recorded with all original budgets,
order and scaling intact in the [existing causal task](../tasks/1638-container-rule-timing-exceeds-budget-late-in-unit-ci.md).
No unsafe whole-local-run repeat; final normal CI and full landing-lot
unit/sanitizer/deep coverage are pending, not implied by isolated or fuzz
passes. No self merge.

## Final-head CI and clean-current-main control: blocked, not ready

Final real non-skip head `1b5ac8cce7dfb86feacccc4847db3020383c8bb4` runs
[53093940934](https://github.com/kb019063-hue/jarvis-worker/actions/runs/53093940934):
**completed failure, 10 passed / 1 failed / 11 policy-skipped jobs**. The
single failure is unchanged 906 in the 415-second ordinary whole-unit step:
216.601 ms / 200 ms, control 1.4555 ms, scale 1. All browser/layout/pixel,
model, conformance and documentation jobs pass. No final-head green CI is
claimed; no ready handoff is made from this failure.

A single exclusive archived-current-main **normal** whole-run control now
reproduces the same failure without this phase: `make -j1 test` on
`01681e5b8a10eaee19db07d944896bc3eae82234`, fresh main observer-binding and
original suite translation-unit compiles (unchanged ordinary objects reused).
224.539 ms / 200 ms, control 2.17353 ms, scale 1; make exit 2 after
1032 PASSED markers / 1033 tests started. Exact preparation/provenance and
binary hash are recorded in the existing causal task. This finally supplies
a local current-main whole-process reproduction, but is **not** a main GitHub
CI run or proof of cause. It does not turn any failed run green.

The watch #1798 report also records repeated 906 lot failures followed by
one ordinary-unit lot pass; that latest lot failed sanitizer-unit coverage
and was not landed. Its stated watch ends at 05:39 UTC. This feature stays
**draft/WIP**, awaiting the landing owner's disposition of the reproduced
pre-existing blocker, then genuine final normal CI and full landing-lot
unit/sanitizer/deep passes. No failed-head rerun loop, test-policy workaround,
unsafe memory-exhausting compilation, source push after ready, or self merge.
All local build/test/fuzz and CI-wait processes have ended.

## Reconciliation with landed Phase 1810

Dependency #1810 merged at `2027-01-02T12:46:42Z`. This branch now merges
actual main `6fe8e8b6a976a506262c8092225a636f3d974189`, rather than copying
an open claim's patch. Its only conflict is the shared 1638 timing task:
kept main's completed-task/1810 diagnosis and sweep-cost follow-up, plus this
phase's exact failed-run and independent clean-main reproduction evidence.
Neither diagnosis is erased or attributed to this feature. The 906 wrapper,
new suite 1810 and landing owner's sanitizer job changes are inherited from
main; no additional timing, collector, harness or CI change is made here.

The restored workspace first had source bytes matching pushed head `1b5208a`
but Git HEAD at its base. Verified every restored new file against the pushed
branch, realigned only index/HEAD with a mixed reset, unshallowed history, then
merged main. No feature work was lost, no branch switch and no remote reset.

Main's push run 53299614316 fails ordinary suite 1516's initial-worker-state
assertion at line 182, while the identical lot tree passed run 53296192491.
`check_pr.py` explicitly reports main is not broken; the landing owner has
already recorded that intermittent failure on board #1378. No duplicate task,
expectation change, worker timeout or runtime workaround is introduced here.
The previous phase's evidence remains pinned to its original source. Fresh
current-main baseline, native/browser verification and final CI are pending
on this reconciled tree; the PR stays draft/WIP while measuring it.

### Fresh native result and a different full-run failure

On reconciled code `edd18bdeb`, main baseline CLI and an identical copy build
freshly from archived `6fe8e8b`; both SHA256
`29a18aa852b3eea6fe896a5ad4a3c70dfc3e99b5157b52f042e6752901bf9467`.
Only source-identical ordinary engine objects are reused for the branch;
the feature observer binding and its full native test translation unit are
compiled normally on the merged source. No dependency/runtime/harness edit.

The exact normal wrappers for **1804, 1638, 1605, 1511, 1810 and 906 all
pass**. The first four still exercise the independent API/lifetime contract;
the last two verify the independently landed timing measurement work without
altering it. Isolated 906's two-rule window is 3.9392 ms / 200 ms (control
1.8119 ms, scale 1).

The subsequent exclusive original `make -j1 test` **fails**, not passes:
1340 PASSED markers / 1341 tests started, then browser-server history's
`back_resp.success && .../demo/index.html` assertion, main test source line
20051 (unchanged). At the last observation the process has 3,825,756 KiB RSS
and only 87 MiB host availability. A stop request finds it already exited;
make exit 2. No sanitizer report or kernel-OOM cause is established, nor is
the response body captured. No unsafe whole-process rerun or pressure control.
One exact original browser-server isolated wrapper then passes. That is not
a whole-run pass or causal explanation; the [separate discovery task](../tasks/1804-browser-history-assertion-fails-late-in-unit-run.md)
records full provenance and the unresolved question.

Branch CLI SHA256
`5e22725fce86957caf8333f87ee047d178a692e01a1413b574a97c54e0d1ced1`;
normal test binary
`3d743594a72c295eeff8f43cba520d17b8ab72c045f95b94f97c343c8cf0e786`.
Genuine passing normal CI and full sanitizer/deep landing coverage remain
required; isolated checks or older-revision fuzz do not replace them.

### Fresh browser, ordinary differential and cost evidence on merged code

Reconciled code `edd18bdeb` (evidence-only checkpoint `9d0b7bf8f`), fresh
Chromium 158 rather than inherited output files: actual separate-main
three-way trial **105 lines, 95 mended, LOST 0**, branch differs on zero.
Older 1511/1533/1577/1605/1638 pages again match on both binaries in all
**1633 snapshots**, no lost or mended old line. Original string-reflection
page again matches **238/238** with freshly installed jsdom 31.0.0. jsdom's
unsupported new-member behavior is not used as corroboration.

All eight original normal targets run sequentially and exit 0:

| Target | Reconciled-tree actual result | Seconds |
| --- | --- | ---: |
| conformance | 1973/1973 HTML trees | 6.023 |
| js-conformance | 1203/1203; everyday 90/90 | 13.706 |
| dom-conformance | 678/678; everyday 68/68 | 2.507 |
| url-conformance | 1188/1188 | 0.140 |
| xml-conformance | 1718/1718 counted; 2585 documents, 261 canonical forms | 4.155 |
| wpt | 20336/20856; 520 listed failures, zero unlisted, 521 files | 21.366 |
| diff-trees | Four 1500-page corrected-parse5 sets, zero differences | 30.598 |
| diff-xml | 4000 documents, zero agreement-rule differences; 3000 round trips | 8.312 |

This phase does not claim the gain from inherited main changes as its own.
No new floor/corpus/ledger/count change accompanies these results.

Cost is measured again, with all other checks stopped, three 2000-pair batches
and explicit GC between batches, using two identical fresh-main binaries:

| Workload median ms | Main copy 1 | Main copy 2 | Reconciled implementation |
| --- | ---: | ---: | ---: |
| Internals default write/read | 0.935 | 0.930 | 1.495 |
| Existing Element reference control | 2.155 | 2.100 | 2.085 |
| Existing internals string control | 1.425 | 1.445 | 1.395 |

The added work remains about 0.56 ms per 2000 pairs against an untyped
expando, **not equivalent native work or a performance improvement**. Old
controls move by a few percent and support no broad performance guarantee.

No fresh local sanitizer-unit or deep run is attempted. The seven sanitizer
CLI fuzz parts and 105-snapshot sanitizer CLI pass earlier in this document
belong to **pre-reconciliation production code `14738ba`**, not the merged
tree; they must not be relabelled as fresh. Main's landed combined tree passed
full run 53296192491, but that does not verify this added feature. Passing
normal final-head CI and full changed-tree landing-lot coverage, including
unit/sanitizer/deep/fuzz, remain mandatory. Known native-TU headroom and the
new near-limit whole-normal observation are not bypassed with a manual
harness, environment override, unsafe repeated compile/run, or altered test.

The final non-skip verification push is prepared only after source/doc/suite
checks and latest PR comments are read. The PR remains draft/WIP until its
own genuine normal CI completes green; no self merge at any point.
