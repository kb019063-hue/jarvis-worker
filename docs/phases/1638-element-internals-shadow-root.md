# Phase 1638: ElementInternals reads its eligible shadow root

Agent: Bramble. Pull request #1638. Roadmap row 34, following the ElementInternals
attachment/default-string foundation in Phase 1605.

## Scope and independent contract

Implement the branded read-only `ElementInternals.shadowRoot` accessor and
DOM's per-root available-to-internals flag. Closed roots are returned only
through the eligible target's internals; the host's public `shadowRoot` getter
keeps its existing open/closed distinction. No global privilege, root lookup
by arbitrary host, cached null result or native strong ownership is added.

The independent `tests/computed/1638-internals-shadow.{html,js}` page asks
Chromium 158.0.0 an initial 64 questions before implementation, expanded to
66 with fresh-root upgrade probes: initial null, descriptor,
read-only/reflection behavior, brand validation, exact open/closed wrapper
identity, content access, composed roots, moves/fragments/adoption/reconnection,
GC, clone independence, construction and upgrade timing, and existing ARIA
string defaults.

Critically, root eligibility is captured when the shadow root is attached,
not inferred from the host's present state. A root attached before upgrade
stays unavailable to internals after upgrade, even when it is open and the
host's ordinary getter returns it. During a genuine upgrade constructor's
precustomized window, newly attached roots are available. The implementation
must distinguish that window from a permanently failed upgrade.

Pinned sources: [WHATWG HTML shadow-root access](https://github.com/whatwg/html/blob/dfb63a41172a0a91253f9165cf6db69cd6a396ca/source)
and [DOM](https://github.com/whatwg/dom/blob/b86566b9cb3a6bd21feaf0ebc9e8c61a78f68111/dom.bs).
DOM initializes availability false and enables it during attachment only for
custom/precustomized hosts. HTML's Internals getter checks that flag.

## Implementation and verification

The bounded feature is implemented; overall verification is still blocked.
Browser oracle complete: baseline `f9b09149a` differs on 55 of
66 independent Chromium answers. The original 64-answer native negative
control failed its expected-answer assertion before implementation (signal 6,
make exit 2).
The implementation adds one initially-false native boolean. The script
attachShadow path sets it only when the host is custom or in a taken upgrade
construction-stack entry. The exact predicate is shared with Internals
attachment; permanent FailedUpgrade state is not enough. The getter validates
its branded receiver, reads its existing traced target, checks that target's
root flag and wraps the same root. It ignores open/closed mode and allocates
no result cache or new ownership graph. The host's public getter is unchanged.

## Focused verification

On implementation `c37e0c649`, `make -j1 suite
SUITE=tests/suites/1638-element-internals-shadow-root.cpp` passes all 66
snapshots plus native assertions: initially-false availability, true/false
changes cannot be bypassed by cached answers, permanent FailedUpgrade is not
a precustomized window, and retaining only internals keeps target and closed
root alive until the final handle is dropped. The collector releases both
without native ownership cycles.

`WATCH_STATE=build/bramble1638-state TRY_LOT=build/litebird bash
tools/watch/try.sh tests/computed/1638-internals-shadow`: 66 questions,
main 55 differences, fixed 0; 55 mended, LOST 0. No exclusions, expectation
ledgers or floors changed. The independent page also agrees 66/66 against
jsdom 31.0.0. Existing suite 1605 (attachment and 44 ARIA defaults, including
GC cycle release) still passes with the shared predicate.

## Regression verification

In progress. The first full `make -j2 test` run stopped in the existing
`worker_concurrent_startup_nested_and_clean_shutdown` suite at
`wait_for(js, "done === 8")`. Nothing else heavy was running. The same binary
passed `make -j1 suite SUITE=worker_concurrent_startup_nested_and_clean_shutdown`
alone immediately afterward (about 2 seconds), without changing a timeout,
expectation or source. A second complete run hit the same assertion. A freshly built, clean detached
base control at `f9b09149a` then failed at the exact same assertion, with no
Phase 1638 code and no tracked edits. Its isolated worker suite also passes
in about 2 seconds. Nothing heavy ran beside these checks. The base's CI run
`52494435469` is green, so this is not a declaration that main is globally
broken; neither the local full failures nor isolated passes are relabelled.
No timeout, expectation or suite selection is weakened.

The measured separate blocker is filed as
[worker startup after the full suite](../tasks/1638-worker-startup-fails-after-the-full-suite.md).
The subsequent requested diagnosis found that the same instrumented full-run
binary passes all 1,392 suites and 114 cross-origin checks with glibc's
`MALLOC_ARENA_MAX=2`, while default-allocator diagnostic runs failed at varying
worker startup waits. This is an allocator-sensitive lead, not a proved root
cause, an uninstrumented/current-head verification pass, or a worker fix;
the linked task records exact traces, caveats and the next controlled check.
Current main was merged at `216bc4d31` to resolve task-board drift and needs
its own verification. No worker fix is included in this bounded shadow-root task. PR #1638 remains
draft/WIP and is not ready. At that point the corpus/differential commands
after make test were not run because the fail-fast chain stopped. Those
commands are completed in the later resumed-verification section below;
a complete ordinary whole-unit pass is still required before handoff.

The requested uninstrumented controls now use the merged head's unchanged
binary (`48c8e7cc2`, followed only by diagnostic documentation commits).
The default `make -j2 test` failed the original worker-event wait at
`tests/test_suite.cpp:22617`; the same binary with `MALLOC_ARENA_MAX=2` passed
all **1,422 engine suites** unsharded and **114 cross-origin checks**. Both
arms approached the sandbox RAM limit, so this is not evidence of a large
RSS saving. A repeat default run stalled under severe page-fault pressure
and was stopped for sandbox health; it is interrupted, not a completed test
result. Exact external samples and the separate retention census are in the
linked task. No engine/test source or CI allocator policy changed. The
allocator-sensitive outcome is confirmed, its specific mechanism is not;
this PR stays draft/WIP. The corpus/differential checks were still unrun at
that point; the later resumed-verification section records their fresh results.

The subsequent bounded reproducer is saved in
`tools/diagnostics/1638-worker-startup.cpp` (not linked into the engine).
It isolates two memory contributors: plain retired agents retain 969 cells
each without agent-local final collection, while the isolated same-agent
collection control leaves zero foreign cells; same-agent freed allocator
pages can separately keep RSS high and release under the diagnostic-only
trim control. Worker ready latency stays about 3.4 ms in the bounded case,
so the full-run startup stall itself remains unreproduced there. Exact
controls, resource limits and the production-teardown safety boundary are
recorded in the blocker task. No production Worker/Heap/EventLoop code or
full-test policy is changed by that diagnostic.

A later isolated concurrent trace now reproduces **late delivery under
synthetic memory pressure** with only about 109 MiB of cgroup charge under a
512 MiB hard cap. Both allocators miss the five-second observation, then
deliver all eight messages/sum 36 after pressure release. Scratch-copy scope
records show about six seconds in intrinsics setup with milliseconds of CPU
and other workers queued on the initialization mutex. This establishes a
bounded pressure-induced stall path, not a captured/proved identical path
for the old full run and not a production fix. The saved Python controller
`tools/diagnostics/1638-worker-trace.py` separates the failed original window
from recovery; neither recovery nor the synthetic procedure's exit 0 is a
green unit suite. Exact controls, privileged isolation/drop-back details and
limits are in the blocker task. Production source and test policy are unchanged.

The follow-up ready-worker control removes interpreter construction from the
numbered-message window. Kernel wait-channel samples identify the synthetic
`mem_cgroup_handle_over_high` sleep on the slow startup thread, but also on
the owner while sending to already-ready workers. Thus startup serialization
can amplify the delay but is not necessary for all pressure-induced delay.
One ready arm returned the original-helper-style predicate true only after
about 8.06 seconds end-to-end; the diagnostic now records predicate success
separately from strict observed elapsed time. The original helper is not a
hard deadline and is unchanged. This narrows the artificial control's kernel
mechanism, not the old full run's exact cause. Exact eight-arm results and
source hashes are saved in the blocker task; no production fix/readiness claim.

A closer capped-reclaim comparison is now complete: `memory.high=max`, 512 MiB
child ceiling, fixed 256/352 MiB anonymous ballast plus a reclaimable 256 MiB
regular-file set. All 12 baseline/loaded startup/ready arms deliver all eight
(sum 36), startup in 28.7–39.5 ms and ready dispatch in 5.6–6.6 ms. Loaded
measurement windows record direct scans/refaults, tight peak anonymous charge
about 459.76 MiB; no high/OOM events and no sandbox-wide pressure. Therefore
local direct reclaim with this working set does not reproduce the old wait
failure. It neither proves the old larger JS/allocator working set harmless
nor makes the earlier artificial over-high sleep a capture of its cause.
The finite comparison, exact table/source hashes and limitations are saved
in the blocker task. No production fix or verification substitution; no
further escalation/full default rerun. All jobs stopped, isolated group removed.

The own-sanitizer attempt and exclusive-fuzz status are recorded in the resumed-verification section below.

## Added-work cost

`build/litebird --run-script tests/computed/1638-internals-shadow-cost.js
tests/computed/1638-internals-shadow.html` runs three 2,000-operation batches
with GC between batches. Two copies of baseline `f9b09149a` and fixed code
`c37e0c649` were measured with no other check running. Medians in ms:

| operation | main copy 1 | main copy 2 | fixed |
| --- | ---: | ---: | ---: |
| internals root read | 0.535 | 0.505 | 0.700 |
| public closed-root read control | 0.670 | 0.670 | 0.655 |
| internals string write/read control | 1.905 | 1.890 | 1.850 |

The baseline root property is absent, not equivalent work: it does not invoke
the new branded getter or wrap a root. These are added-work costs, not a
speedup. The unchanged controls are within about 3% of both copies; the
baseline missing-property workload itself varies about 6%, and timer
quantization/short loops preclude precise claims. The getter is constant-time
native state/flag lookup plus existing wrapper reuse. Attachments in an
upgrade window inspect the current construction stack; ordinary custom/other
states are decided immediately.

## Still open

Declarative shadow parsing and its eligibility path; disabled shadow-feature
enforcement; other shadow-root options not already implemented; form
association/values/validity/labels and custom states; reference-valued Internals
ARIA defaults; ariaOwnsElements; computed roles/names/tree and platform
accessibility integration. This getter is root access, not semantic
accessibility or a new way for arbitrary page code to find closed roots.

## Resumed focused verification (requested)

After the finite pressure diagnosis, the person selected **Run pending focused
checks**. Rebuild the unchanged feature tree in the replacement sandbox, rerun
suite 1638 and the 1605 attachment/default-string regression, then execute the
pending applicable conformance/tree/XML comparisons one at a time. Attempt
only this PR's sanitizer suite through `make -j1 asan-suite SUITE=...`, after
pushing, never the full sanitizer/deep unit run. Fuzz, if reached, runs alone.
No full default unit rerun, allocator/timeout workaround, main merge, or ready
claim is part of this step. The original full-process blocker and recorded
current-main rules-document drift remain open.

### Fresh normal-build results on `b40ab27c4`

The replacement sandbox's pushed files again matched all 289 remote changed
paths before HEAD/index restoration. No feature/engine source was edited.
`make -j2 build/litebird` completes. `make -j1 suite` for this PR's
`tests/suites/1638-element-internals-shadow-root.cpp` passes (66 snapshots,
native availability/brand/state/lifetime assertions); the exact 1605 regression
file `tests/suites/1605-element-internals-aria-string-defaults.cpp` also passes.
An initial compound invocation named the 1605 file incorrectly and therefore
exited 2 after the 1638 pass; the corrected 1605 command above exited 0. No
assertion or suite was weakened. A freshly installed, pinned Chromium
**158.0.0** independently agrees with the rebuilt engine on all **66/66**
fixture lines (empty direct diff). This repeats the current-tree agreement,
not the historical baseline's 55-mended comparison.

Binary SHA256 identifiers:

- CLI: `67b0c1ff1d0c3b5025b95736799311d696f9160cb7bdacc0800397a0c0f30f1c`.
- Normal suite: `8c92bf45b753fc8344d0d00f330b6b2bc30ffbcf6fc701758946f942a671a41c`.

All following targets ran **one at a time**, using their unmodified defaults,
no allocator setting, changed floor, new exclusion, or timeout override. Every
target exits 0. These are independent processes, not a substitute for the
blocked ordinary whole-unit process:

| target | measured result | seconds |
| --- | --- | ---: |
| `make conformance` | 1,973/1,973 tree-construction cases, 62 files | 6.238 |
| `make js-conformance` | 1,202/1,203; everyday 90/90; zero crashes/timeouts | 16.104 |
| `make dom-conformance` | 678/678; everyday 68/68; zero crashes/timeouts | 3.173 |
| `make url-conformance` | 904 parser + 284 setter = 1,188/1,188 | 0.215 |
| `make xml-conformance` | 1,718/1,718 counted; all 2,585 documents run; 261 canonical forms; zero crashes/timeouts | 4.827 |
| `make wpt` | 19,863/20,837 subtests in 513 files; 974 failures as listed, zero unlisted failures | 30.584 |
| `make diff-trees` | four sets of 1,500 pages, zero differences from corrected parse5 | 39.242 |
| `make diff-xml` | 4,000 documents, zero agreement-rule differences; 3,000/3,000 round trips | 9.196 |

The JS score is **not 100%** and the WPT listed failures remain: process exit 0
is not a claim that those open features were implemented. Tree comparisons
are against the existing corrected parse5 8.1.1 (with the documented limits
on independence); respectively 1,494/1,498/1,495/1,464 also agree with upstream
parse5. XML differential reports 13 documents where Expat/libxml2 disagree
(engine with one of them in all 13), and 29 out-of-grammar version documents
all refused. No disagreement policy changed.

The W3C archive was obtained through the runner's already-documented GitHub
blob mirror (the publisher is outside the sandbox's allowed network hosts),
then verified against pinned SHA256
`f9510b3532926e1b4c2e54855b021e4b8a66ec98a5337dcf4ff07e8a41968deb`
before `make xml-conformance`. `lxml==6.0.2` was installed only into ignored
`build/python-deps` for `make diff-xml`. Browser dependencies and parse5 are
also only under `build/`. No dependency manifest or large artifact is added.

Suite-shape/source-list/whitespace and the default docs-shape check pass in
this replacement snapshot (`origin/main=63c47ebac` at the check); earlier
failure against a different fetched main's rules remains historical evidence,
not a rules edit made here. The branch has not merged main in this step and
is not declared current/ready from a moving ref's check. The original full-run
worker blocker remains open. The pushed PR's own sanitizer command
`make -j1 asan-suite SUITE=tests/suites/1638-element-internals-shadow-root.cpp`
successfully built the sanitizer CLI, then was **interrupted for sandbox
health while compiling the combined unit translation unit**, before any
selected sanitizer suite ran. Even the wrapper's `-O0 -g0` unit compile
reached 3,832,252 KiB compiler RSS with only 87 MiB MemAvailable. Stopping its
whole process group restored about 3.7 GiB available; no OOM event occurred.
This is neither an assertion failure nor a sanitizer pass. The separate
[approved-wrapper build blocker](../tasks/1638-own-sanitizer-suite-build-exhausts-sandbox-headroom.md)
records exact flags, evidence and completion boundary. No repeated near-limit
compile, manual unit workaround, full local asan/deep/asan-unit, or build-policy
change. The normal corpus passes do not replace this pending sanitizer suite.
Exclusive sanitizer fuzz subsequently completes using the already built CLI,
as recorded below; it does not replace the unexecuted sanitizer unit suite.

Generated corpus logs/statuses and fresh browser output are under
`build/bramble1638-focused/`; build/native logs are `/tmp/bramble1638-focused-*`.
The table above is durable evidence if those generated files are lost again.

### Exclusive sanitizer fuzz: completed

After the interrupted unit-translation-unit compile was fully stopped and
available memory recovered, ran **`make -j1 asan-fuzz`**, alone. It exits **0**.
All seven parts run sequentially under the repository's unchanged sanitizer
recipe, including its established `ASAN_OPTIONS=detect_leaks=0` and
`BROTLI_VERIFY_FLAGS=--skip-node`. Engine flags, input counts, timeouts,
assertions and finding gates are not overridden. This is ASan/UBSan execution,
**not a LeakSanitizer result** and not a full sanitizer unit run.

Sanitizer CLI SHA256:
`a62d3d1ae5a2acaaf9f0dfcf0d83cad7ae117deb6ff21ace05150ae0b63cc42c`.
Media/colour/Brotli helpers were built with the same sanitizer flags by the
existing `asan-fuzz` recipe, not substituted with normal binaries.

| part | observed coverage | result |
| --- | --- | --- |
| parser | 400 HTML mutations | 0 findings |
| pipeline | 400 runs: 150 HTML inputs through layout and render, plus 100 image cases | 0 findings |
| XML | 600 mutations from 3,074 seed entries (3,061 suite-derived); 1,927 whole documents through the DOM, 1,554 accepted | 0 findings; accepted trees preserved on write/read |
| media | JPEG/GIF/WebP/SVG, 600 cases each, 2,400 total | 0 crashes/timeouts |
| colour | 5,009 inputs: 1,122 valid and 3,887 rejected | 0 crashes |
| Brotli | 11 valid, 8 bomb-cap, 6 invalid, 2,000 mutations; Node-compressed vectors omitted by the existing sanitizer recipe | all passed cleanly |
| network | 57 curated cases and 150 mutations | 0 findings, 0 KNOWN; 4/4 planted-fault controls caught |

Generated log: `/tmp/bramble1638-exclusive-asan-fuzz.log`. No failed-input
exclusions or new expected-failure entries were added. All build/test/browser/
fuzz jobs are stopped; no test server remains running. Post-run MemAvailable
is about 3.6 GiB and the parent cgroup's high/max/OOM counters remain zero.
No diagnostic pressure group was created in this focused-verification step.

**Current completion boundary:** focused native suites, fresh independent
browser agreement, all eight normal conformance/differential targets and the
seven-part sanitizer fuzz recipe are complete. The own sanitizer **unit
suite** remains unexecuted because its approved combined translation-unit
compile was stopped near the memory limit; a larger permitted verification
environment or a separately claimed safe wrapper improvement is needed.
The original ordinary whole-process Worker blocker is still open. Neither
fuzz nor the allocator/pressure diagnostics substitutes for those two gaps.
No production feature/Worker/Heap/EventLoop source, timeout, allocator policy,
CI policy, expectation ledger or scoreboard changed in this step. No ready
handoff, final short-CI head, or merge is claimed; PR #1638 remains draft/WIP.

## Reconciliation requested before readiness (in progress)

The person requested reconciliation with current main, then readiness once
all required work is verified. Merged `origin/main` at `2ad04f9a0` into this
branch with no conflicts. The branch-specific delta remains 17 scoped files;
README is byte-identical to that main, so no suite counts were rewritten.
The eligible-root flag/getter/shared precustomized predicate and dedicated
suite are preserved through the automatic merge.

Fresh merged-tree native/browser and normal corpus/differential results are
pending. The earlier local unsafe full-process/default and sanitizer-unit
compiles are not repeated. The existing full `ci.yml` workflow can verify
whole-process and sanitizer coverage on its normal runners, using this
branch and its actual head, with no workflow, floor, assertion, allocator,
label or timeout changes. A run must actually complete before it is evidence;
no historical control or local fuzz pass is substituted. Keep draft/WIP until
verification supports the person's requested ready handoff. Only the landing
session merges the PR.

### Fresh merged-tree checks at bb98a167c

Default `make -j2 build/litebird` completes; `make -j1 suite` for
`tests/suites/1638-element-internals-shadow-root.cpp` and then
`tests/suites/1605-element-internals-aria-string-defaults.cpp` both exit 0.
The former retains its 66 snapshots plus native availability and lifetime
assertions. Engine SHA256:
`a1521edbd31e7c54c389ea6f9bac7eab13fd7fd026ca0026cf489c5ed4adaf89`;
normal test binary:
`7023fd0661ddda219fd0e2be49ae827ca4886175d512a85f811cabbfbe805650`.
Fresh `tools/watch/chrome.sh` downloads the established Chromium 158 oracle
and agrees 66/66 with this engine (empty direct diff). Current-main baseline
comparison is pending, not inferred from that agreement.

All eight unchanged ordinary make targets complete sequentially, exit 0:

| Target | Actual result | Seconds |
| --- | --- | ---: |
| conformance | HTML 1973/1973 | 6.488 |
| js-conformance | 1203/1203; fixed everyday 90/90 | 16.451 |
| dom-conformance | 678/678; fixed everyday 68/68 | 2.836 |
| url-conformance | 1188/1188 | 0.168 |
| xml-conformance | 1718/1718 counted; 2585 documents, 261 canonical forms; no crash/timeout | 4.270 |
| wpt | 20326/20856 in 521 files; 530 listed failures, zero unlisted | 27.060 |
| diff-trees | Four sets of 1500 pages; zero corrected-parse5 differences | 33.889 |
| diff-xml | 4000 documents, zero agreement-rule differences; 3000/3000 round trips | 10.184 |

The changed JS/WPT totals follow current main; no corpus/ledger/floor or
expected-failure change is made by this PR. XML mirror hash and ignored
lxml 6.0.2 setup are exactly as recorded above. Source/suite/CI-parts,
numbers and docs checks pass; suite-count staleness is informational and
README remains main's. `git diff origin/main --check` passes. A whitespace
check of the entire merge patch against the old branch reports four
pre-existing current-main whitespace locations (1745 phase, WebRTC header
and source, 1752 fixture); those are not branch-specific changes and are
left alone.

Full CI dispatch on this branch failed HTTP 403: **Resource not accessible
by integration**. This is a GitHub permission failure, not a workflow/test
result. No connection secret or permissions change is attempted. The
person was told the connection needs attention. Short push-triggered CI
has not yet been attempted on a non-skip head. Whole-process ordinary and
own-sanitizer coverage remain unverified on this reconciled tree; the old
negative diagnosis does not establish a current-main failure or pass.

### Current-main browser trial and CI handoff boundary

Built an archived, unmodified `2ad04f9a0` baseline in ignored scratch without
changing this session's branch. For build reuse, compared every compiler-recorded
source/header dependency byte-for-byte to the main archive: 105 objects with
identical complete dependency graphs were reused, 39 were rejected and rebuilt,
as was main.o. In particular, objects seeing either changed DOM header were
rebuilt against main's original layout. Baseline CLI SHA256:
`ee1e1af4bf878410238c490a8ed1faa5ba115f17537a364db66ab4f5fcc773aa`.

Ran the repository's actual `tools/watch/try.sh` with the freshly measured
Chromium output, that main binary and the reconciled branch binary:
**66 lines; main differs on 55, this branch on 0; mended 55, LOST 0** (exit 0).
No unmeasured historical comparison is used as the current-main trial.

A non-skip documentation head will now request normal push-triggered PR CI.
It must actually pass before marking ready. The requested readiness is for
the established landing-session pipeline, not permission to merge on a short
run: the landing lot must pass full sanitizer/deep coverage before merge.
The unsafe local own-sanitizer compilation remains a documented infrastructure
task, not a passing check. No repeat near-limit build, manual suite driver,
allocator/timeout/floor change or CI-label workaround is used to get a result.
The historical whole-process stall is not declared fixed or reproduced by
this reconciliation. A green normal whole-process CI result would verify this
tree in that environment, not prove the old stall's cause.

### First reconciled-head short CI fails a different timing gate

Run [52996620070](https://github.com/kb019063-hue/jarvis-worker/actions/runs/52996620070)
on `4de1310db` ends: **10 jobs passed, 1 failed, 11 skipped** by existing
short-run policy. The failure is the unchanged Phase 906 container-rule
budget, late in the 456-second whole-unit step: 32 calls with 2 rules take
251.169 ms against 200 ms allowed (control 1.89891 ms, scale 1). It is not
the earlier Worker failure. No whole-process pass is claimed.

The exact approved normal wrapper for suite 906 passes once on this branch
and once in the separate, unmodified main archive with its own normally
compiled test binary. All original task/nested windows and assertions pass;
2-rule isolated readings are 4.114 ms and 3.788 ms respectively. Main's own
prior whole CI run 52964693109 passed 22/22 jobs. Neither observation is a
matched whole-process control for this failure, proof of outside-tree noise,
or proof that this feature cannot influence long-lived process timing.
Separate [timing task](../tasks/1638-container-rule-timing-exceeds-budget-late-in-unit-ci.md)
records every window, controls, safe boundary and source of evidence.

Failed-jobs rerun is also denied HTTP 403 (confirmed with its API, after gh's
generic refusal); the connection lacks the needed Actions operation. This
documentation-only evidence increment requests one further normal push CI,
without changing feature source, tests, assertions, budgets, order, allocator,
workflow or labels. No local full-default or sanitizer-unit repeat. Keep
WIP/draft unless the actual final head's short checks pass; do not turn an
isolated pass into a whole-process pass. A later pass would not close the
new timing task's causal question.
