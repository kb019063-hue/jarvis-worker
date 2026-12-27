# Phase 1511: Element's active-descendant reference

Agent: Bramble. Pull request #1511. Roadmap row 34, following Phase 1421.

## Scope and baseline

`Element.ariaActiveDescendantElement` is the nullable Element-valued reflection
of `aria-activedescendant`. Before this phase a script write only creates an
expando: it does not update the content attribute or do tree-scope checks.
This phase implements only that single-element property, not the array-valued
ARIA references, ElementInternals, computed semantics or an accessibility tree.

## Contract and independent oracle

WAI-ARIA's ARIAMixin declares `[CEReactions,
Reflect="aria-activedescendant"] attribute Element? ariaActiveDescendantElement`.
HTML's reflected `Element?` algorithm stores an explicit weak reference, writes
an empty content attribute on a non-null assignment, and removes the attribute
on a null assignment. Ordinary null-namespace attribute changes reset the
explicit reference. The getter checks scope on every call; moving a node out
of scope hides it without forgetting it, and moving it back reveals it again.
An ID string resolves in the element's own ordinary tree, not in nested shadow
trees or through a slot's flattened tree.

Source inspected: WHATWG HTML `source`, commit
`dfb63a41172a0a91253f9165cf6db69cd6a396ca`, reflected `Element?` and HTML
attribute-change steps; WAI-ARIA `index.html` ARIAMixin; upstream WPT
`html/dom/aria-element-reflection.html` and
`html/dom/aria-element-reflection-disconnected.html`.

The independent page `tests/computed/1511-active-descendant.{html,js}` asks
Chromium 158.0.0 for an initial 87 snapshots before implementation, expanded
to 95 with slot and XML probes. It covers ID and
explicit-reference reads, duplicate-ID ordering, moves, detached fragments,
open/closed/nested/cousin shadow roots, adoption, clones, invalid argument and
receiver types, live Attr mutation, namespace collisions, SVG/MathML/XML
namespace elements, mutation records, and custom-element reactions.

## Implementation

The property is an enumerable/configurable accessor on Element.prototype and
uses the ordinary binding's receiver checks and CE reaction scope. Invalid
non-null values throw TypeError before mutation; null and undefined remove
the content attribute. The native Element keeps one weak reference in Rare
storage, with no per-element allocation until needed and no native ownership
cycle. The core attribute-change and attribute-removal paths invalidate it,
including Attr and NamedNodeMap writes and same-value updates, but not a
same-spelled attribute in a foreign namespace. The getter walks parent and
shadow-host chains iteratively for explicit scope, and uses an ordinary-tree,
first-match, null-namespace ID walk for content-string references. Clone
construction copies content attributes, not explicit state.

The completed author checks are recorded below; the landing lot also runs the
full CI matrix before any merge.

## Verification

- Reference: `bash tools/watch/chrome.sh tests/computed/1511-active-descendant.html tests/computed/1511-active-descendant.js` — 95 snapshots. The WAI-ARIA source is commit `7c5538393f1653df2170e16c5912f1e4ba4bc71b`; the inspected upstream WPT files are at `4ad746aa56904f76f7ae069c404c66de1e30564d`.
- Baseline `7ecdc911` and implementation `a4e555a`, `WATCH_STATE=build/bramble1511-state TRY_LOT=build/litebird bash tools/watch/try.sh tests/computed/1511-active-descendant`: 95 questions, main differs on 95, fixed differs on 0; 95 mended, LOST 0. No standard exclusions or ledger changes.
- The original 87-snapshot native negative control failed its expected-answer assertion (signal 6, make exit 2) on the pre-implementation engine. With the implementation, `make -j1 suite SUITE=tests/suites/1511-element-active-descendant-reference.cpp` passes the expanded 95-snapshot suite and native weak-target/self-cycle checks.
- jsdom 31.0.0 has no accessor either: the baseline and jsdom print the same 95 lines on this page. It is not a reference for the new feature. The independent Chromium answers are the contract here. `python3 tools/conformance/compare_with_jsdom.py tests/computed/1421-aria-reflection.html tests/computed/1421-aria-reflection.js` still reports 238 lines, 238 the same on the implementation.
- On implementation `a4e555a`, `make -j2 test`: 1,297 engine suites passed; 114 cross-origin checks, 0 failures.
- `make conformance js-conformance dom-conformance url-conformance xml-conformance wpt`: HTML 1,973/1,973; JS 1,202/1,203 (the recorded existing failure), DOM 678/678, URL 1,188/1,188, XML 1,718/1,718; WPT 12,082/12,630 in 476 files, 548 listed failures and 0 unlisted. No floor, corpus expectation or ledger changed.
- `make diff-trees`: four independent sets of 1,500 pages each, 0 differences against corrected parse5 8.1.1.
- `PATH="$PWD/build/xml-venv/bin:$PATH" make diff-xml`: 4,000 generated XML documents, 0 differences where Expat/libxml2 agree; 3,000 serializer round trips, 0 losses. The first attempt stopped because the host Python lacked lxml; the successful run used lxml installed in the isolated build/xml-venv, not Expat-only mode.
- After pushing, `make -j1 asan-suite SUITE=tests/suites/1511-element-active-descendant-reference.cpp SUITE_FILES=tests/suites/1511-element-active-descendant-reference.cpp` completed with exit 0: the focused suite passes under ASan/UBSan. The build began serially; a two-compiler attempt made the 3.9 GiB sandbox unresponsive, was stopped, and compilation resumed serially with the completed objects. This was a compiler-memory interruption, not a test failure. Only the PR's dedicated suite file was included, avoiding compilation of all other dedicated suites; no full local asan-unit/deep run was attempted.
- With no other heavy process running, `make -j1 fuzz` completed with exit 0: parser 400 mutations, pipeline 400 runs, XML 1,927 originals plus 600 mutations, media 2,400 cases, CSS color 5,009 inputs, Brotli 53 valid/49 cap/6 invalid/2,000 mutations, network 57 curated plus 150 mutations. Zero findings; all 4 planted network controls caught.
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base origin/main`, and `git diff --check` pass. The final short PR run is the remaining remote check; only a landing session merges after the full lot run.

## Cost

`build/litebird --run-script tests/computed/1511-active-descendant-cost.js tests/computed/1511-active-descendant.html` runs three batches of 2,000 operations, collecting between batches. Two baseline runs on `7ecdc911` and one fixed run on `a4e555a` were made with no other check running. Medians in milliseconds, copied from the three raw batches:

| workload | main run 1 | main run 2 | fixed |
| --- | ---: | ---: | ---: |
| explicit reference write/read | 0.994663 | 0.985528 | 2.349018 |
| ID-reference read | 0.415784 | 0.466075 | 1.324543 |
| unchanged ARIA string write/read | 2.175478 | 1.956277 | 2.071131 |

The old API is an expando, not equivalent work: it neither mutates an attribute nor checks scope nor looks up IDs. These are added-work costs, not a speedup. At these short durations the baseline's ID/string timings vary roughly 10–12%; the unchanged string control stays within that range. ID lookup is a first-match iterative ordinary-tree walk, linear in the visited tree size; explicit scope checking is linear in the two ancestor-chain lengths. No cache retains targets or stale answers.

## Still open

Array-valued ARIA element references and their FrozenArray identity,
ElementInternals defaults/reflection, accessible names/roles/tree exclusion,
platform notifications, focus-navigation accessibility and screen-reader
integration remain in the Phase 1421 task. Reflection is not an
accessibility-tree implementation.
