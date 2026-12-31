# Phase 1533: Element's controls reference array

Agent: Bramble. Pull request #1533. Roadmap row 34, following Phases 1421 and 1511.

## Scope and baseline

Only `Element.ariaControlsElements`, the nullable FrozenArray-valued reflection
of `aria-controls`, is in scope. Before this phase it is an unrelated expando:
there is no IDREFS resolution, attribute synchronization, filtering or frozen
snapshot/cache behavior. Other ARIA reference arrays and ElementInternals
remain open; this is not an accessible-role/name/tree implementation.

## Independent contract

The oracle `tests/computed/1533-aria-controls.{html,js}` asks Chromium 158.0.0
an initial 114 questions prepared before implementation, expanded to 124
with GC/snapshot, authored-call-throw and arguments-object probes. The baseline at `0998aa3a`
differs on 117. It covers absent versus present-empty attributes, ASCII-only
ID token splitting, duplicate IDs, order, frozen descriptors and mutation
refusals, same-content identity, immutable historical snapshots, explicit
assignment/copying, conversion and failure atomicity, iterator access/step
ordering and errors, GC during conversion, moves/adoption, nested/closed
shadow trees, detached fragments, clone exclusion, null-namespace mutation,
SVG/MathML/XML, CE reactions and mutation records.

Specifications inspected: WAI-ARIA ARIAMixin's nullable `ariaControlsElements`;
WHATWG HTML `source` at `dfb63a41172a0a91253f9165cf6db69cd6a396ca`, reflected
FrozenArray of Elements and HTML attribute-change steps.

### Measured interoperability details

Content IDREFS preserve repeated IDs and their order. Chromium collapses
repeated elements in an explicit assignment in first-occurrence order. The
literal HTML source's list-append wording does not describe that collapse;
this phase records the browser-compatible choice rather than claiming literal
specification coverage for duplicate explicit lists.

For input conversion Chromium reads a true Array's indexed values (re-reading
length and observing getters), without invoking even a replaced/throwing
Symbol.iterator. For a general iterable it gets Symbol.iterator once, calls
it once, caches next, reads done before value, and rejects a non-Element
immediately without calling iterator.return. Authored exceptions propagate,
and no attribute/reference mutation happens on a failed conversion. These
are independent browser observations, not assumptions about language iteration.

## Implementation and verification

The native Element stores an optional vector of weak references in Rare
storage. Null-namespace native attribute changes/removals clear it; other
attributes do not. Content ID lookup splits on ASCII whitespace, resolves only
requested IDs in a single ordinary-tree walk (first matching element), then
emits the token order including repetitions. Explicit assignments collapse
duplicates and filter scope on every read without deleting hidden references.

The binding converts the entire input before mutation. Native values read
while script can run are rooted through the collector, including the current
iterator/next/result and entries converted so far. The private slot on the
source wrapper stores the cached frozen array; it is GC-traced, not an exposed
own property or native strong pointer. The cache compares the resolved native
element sequence, not attribute text or tree-version counters. Historical
snapshots are never mutated. Missing and present-empty relationships stay
distinct. The existing single-reference scope walk is shared without changing
its semantics and remains covered by suite 1511.

## Completed focused verification

On implementation `6a819db43`, `make -j1 suite
SUITE=tests/suites/1533-element-controls-reference-array.cpp` passes all 124
snapshots plus native weak-reference expiration, self-cycle, independent
single-reference state and null/empty checks. The original 114-snapshot
negative control failed before implementation (signal 6, make exit 2).

`WATCH_STATE=build/bramble1533-state TRY_LOT=build/litebird bash
tools/watch/try.sh tests/computed/1533-aria-controls` reports: 124 lines;
baseline differs on 117, fixed differs on 0, mended 117, LOST 0. There are no
standard exclusions or expectation-ledger changes.

Suite 1511 still passes after the shared scope helper was extracted.
The Phase 1421 independent string page remains 238/238 against jsdom 31.0.0.
jsdom does not implement this new array property either: its entire 124-line
output agrees with the baseline, so Chromium, not jsdom, is the new-feature
reference.

## Regression verification

On final implementation `6a819db43` (repeated after the arguments refinement):

- `make -j2 test`: 1,320 native suites pass; 114 cross-origin checks, 0 failures.
- `make conformance js-conformance dom-conformance url-conformance xml-conformance wpt`: HTML 1,973/1,973; JS 1,202/1,203 (existing recorded failure), DOM 678/678, URL 1,188/1,188, XML 1,718/1,718; WPT 19,006/20,137 in 507 files, 1,131 listed failures and 0 unlisted. No floor, corpus expectation or ledger changed.
- `make diff-trees`: four 1,500-page sets, no difference against corrected parse5 8.1.1.
- `PATH="$PWD/build/xml-venv/bin:$PATH" make diff-xml`: 4,000 generated documents, 0 disagreements where Expat/libxml2 agree; 3,000 serializer round trips, 0 losses. lxml is installed only in the isolated build/xml-venv.

A final conversion refinement distinguishes true Arrays from the engine's
array-backed arguments objects. Those must use their iterator (even with a
negative `length`), not the Array-index fast path. The 124-snapshot suite
covers custom and mapped arguments and passes on `6a819db43`. The complete
plain checks above were repeated successfully on that head. The focused
sanitizer compile was paused before reaching the changed binding and resumed
serially after the new head was pushed and plain checks finished.

- `make -j1 asan-suite SUITE=tests/suites/1533-element-controls-reference-array.cpp SUITE_FILES=tests/suites/1533-element-controls-reference-array.cpp`: exit 0, the focused 124-snapshot/native-lifetime suite passes under ASan/UBSan. Only this PR's dedicated suite file is included in the test harness; engine objects are sanitized. No full local asan-unit/deep run was attempted.
- After sanitizer completion and with no other heavy job running, `make -j1 fuzz`: exit 0, seven lanes clean. Parser 400 mutations, pipeline 400 runs, XML 1,927 originals plus 600 mutations, media 2,400, CSS color 5,009, Brotli 53 valid/49 cap/6 invalid/2,000 mutations, network 57 curated plus 150 mutations. Zero findings and 4/4 planted network controls caught.
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base origin/main` and `git diff --check` pass. The short PR run and full landing-lot CI are the remote gates; only the landing session merges.

## Added-work cost

`build/litebird --run-script tests/computed/1533-aria-controls-cost.js
tests/computed/1533-aria-controls.html` runs three 2,000-operation batches and
collects between batches. Two copies of the baseline binary (`0998aa3a`) and
the fixed binary (`6a819db43`) were timed with no other check running. Medians
in milliseconds, copied from the raw outputs:

| operation | baseline 1 | baseline 2 | fixed |
| --- | ---: | ---: | ---: |
| explicit array write/read | 2.118894 | 1.372593 | 4.277407 |
| two-ID read | 0.532638 | 0.335282 | 2.108039 |
| unchanged ARIA string write/read | 2.399119 | 1.527177 | 1.619102 |
| unchanged single-reference write/read | 2.628961 | 1.838709 | 1.922829 |

The baseline array property is an expando, not equivalent work: it does not
convert input, mutate an attribute, filter scope, resolve IDs or freeze/cache
a result. This is an added-work cost, not a speedup. The two baseline copies vary
roughly 43–59% here; the unchanged controls on the fixed binary lie between
them. The measurements therefore support no precise speed comparison. IDREF lookup is linear
in the visited tree prefix plus tokens/output; explicit filtering walks each
target's/root's ancestor chains. Frozen snapshots are cached only by their
resolved element contents, never by stale tree-version assumptions.

## Landing-return integration verification

Junco returned head `b019fc2` for a merge conflict, not a measured behavior
regression (PR comments 8163367862 and 8163369030). Merged `main` at
`deec6231c` in `da75fea4d`. The two native attribute hooks now retain both
Phase 1473's style-precision invalidation and Phase 1533's ARIA weak-reference
invalidation. Inherited README suite counts, ledgers and task rows are main's;
the PR does not edit them independently.

Six new Chromium 158 snapshots specifically combine CSSOM precision, same-value
style writes, changed/removal/restoration of style attributes, and ARIA writes.
They hold the conflict resolution to preserving both features. The oracle and
native suite now contain 130 snapshots; earlier 124-snapshot results above
remain historical measurements of the pre-integration head.

On integrated tree `a23aae751`, the 130-line browser trial reports main
`deec6231c` differs on 118, implementation on 0: 118 mended, LOST 0. The native
130-snapshot/weak-lifetime suite passes.

The initial added test reused a style declaration after removal/restoration,
and failed at the final precise CSSOM reassignment. A separate control page
that never touches an ARIA IDL property proves this is a main fault:
`tests/computed/1533-style-precision-control.{html,js}` reports 13 lines,
main 3 differences and implementation the identical 3, mended 0, LOST 0.
Its read-before-attribute-write twin already has the wrong computed integer.
The dedicated ARIA/style independence check now uses a fresh declaration;
the control and its disagreements are retained, not excluded or changed into
browser expectations. The separate follow-up is
[the CSSOM rewrite task](../tasks/1533-a-cssom-rewrite-after-restoring-style-keeps-the-rounded-integer.md).
No unrelated style fix is included here.

Integrated tree `a23aae751` passes the repeated plain verification:

- `make -j2 test`: 1,341 native suites, 114 cross-origin checks, 0 failures; includes both 1473 and 1533 and the original 1511/1421 coverage.
- Required corpora: HTML 1,973/1,973; JS 1,202/1,203 (existing recorded failure); DOM 678/678; URL 1,188/1,188; XML 1,718/1,718. With main's newly landed WPT pin `9af3c02`, 19,612/20,800 subtests pass in 507 files, 1,188 listed failures and 0 unlisted. These are measurements of the merged tree, not sums of phase deltas.
- Four 1,500-page corrected-parse5 differentials agree; XML 4,000 generated documents have 0 disagreements where the references agree, and 3,000 round trips have 0 losses.
- The original ARIA string page remains 238/238 against jsdom 31.0.0; suite/doc shape and whitespace checks pass.

The repeated focused sanitizer and exclusive fuzz checks completed successfully:

- After push, `make -j1 asan-suite SUITE=tests/suites/1533-element-controls-reference-array.cpp SUITE_FILES=tests/suites/1533-element-controls-reference-array.cpp` rebuilt the merged engine serially and passed the 130-snapshot/native-lifetime suite under ASan/UBSan, exit 0. No full local sanitizer-unit/deep run.
- With no other heavy process running, `make -j1 fuzz` passed all seven lanes, exit 0: parser 400 mutations; pipeline 400 runs; XML 1,927 originals and 600 mutations; media 2,400 cases; CSS color 5,009; Brotli 53 valid, 49 cap, 6 invalid and 2,000 mutations; network 57 curated and 150 mutations. Zero findings, 4/4 planted controls caught.
- Suite/doc shape and whitespace checks pass on the integrated head. Short PR CI and the landing session's full-lot CI remain the remote gates.

The same 3-by-2,000-operation cost script was repeated without another check
running: two copies of `main` `deec6231c` versus integrated code `a23aae751`.
Medians in milliseconds:

| operation | main copy 1 | main copy 2 | integrated |
| --- | ---: | ---: | ---: |
| explicit array write/read | 1.851116 | 1.704883 | 5.102054 |
| two-ID read | 0.429164 | 0.416189 | 2.020991 |
| unchanged ARIA string write/read | 2.059718 | 2.461052 | 2.304559 |
| unchanged single-reference write/read | 2.571643 | 2.440549 | 2.568525 |

The same added-work caveat applies: main's array property is an expando.
The unchanged controls lie between the two main medians; the string control
varies about 20% between copies, so no precise speed comparison is claimed.

## Still open

Other `aria*Elements` arrays and their own IDL attribute names, ElementInternals,
computed roles/names/descriptions, tree exclusion, accessibility-tree/platform
integration, ariaNotify, focus-navigation accessibility and screen-reader smoke
tests remain in the Phase 1421 task. Literal list-append semantics for explicit
duplicates differ from Chromium as described above; no claim of computed
accessibility is made.
