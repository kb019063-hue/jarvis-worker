# Container-rule timing exceeds its budget late in whole-unit CI

**Done in [Phase 1810](../phases/1810-suite-906s-window-is-taken-on-a-swept-heap.md).**
The failure was to explain or reproduce the Phase 906 timing-budget failure in
PR #1638's reconciled whole-unit CI, and it is now both: reproduced on clean
`main` `01681e5`, whole process, suite 1,033 of 1,491, `221.058 ms` of the 200
allowed with the control at `2.0848 ms`; and explained as one automatic
collection of the cells the earlier suites left unswept, which costs ~3 µs per
cell and lands inside whichever window crosses the per-agent threshold. The
window is now taken on a swept heap and retaken if the collector ran inside it
([finding 1810](../findings/1810-the-timed-window-pays-the-collector.md)); the
assertion, its bound, its scaling, the suite's order and the process lifetime are
unchanged. What that left open is the price of the sweep itself, in
[task 1810](1810-a-collection-costs-three-microseconds-a-cell.md).

## Files

`tests/suites/906-getcomputedstyle-with-many-container-rules.cpp` (unchanged
by #1638), `src/css/StyleResolver.cpp`, and the whole-process native test
runtime. Any implementation or harness work needs its own task claim; this
record introduces no fix or timing-policy change.

## Described in

[Phase 1638](../phases/1638-element-internals-shadow-root.md), after the
person requested reconciliation and readiness for landing.

## Note

Reconciled source head `4de1310db98c8438279f1a9d844180589b1e6708` includes
unmodified main `2ad04f9a0a4ff99d30ac26dfdefcd799695fac1c`.
[CI run 52996620070](https://github.com/kb019063-hue/jarvis-worker/actions/runs/52996620070)
ends with ten passing jobs, one failing job and eleven policy-skipped jobs.
The failing job is Build & unit tests, Engine test suites, after 456 seconds:

```
getcomputedstyle_with_many_container_rules
32 calls with 2 rules: 251.169 ms / 200 ms allowed
control: 1.89891 ms; scale: 1
906-getcomputedstyle-with-many-container-rules.cpp:433
assert(taken <= allowed)
```

This is not the earlier Worker assertion. It is not a browser-oracle or
ElementInternals assertion failure either, but its cause is not established.
The existing test source is byte-identical to clean main. Main's own full
CI run 52964693109 passed all 22 jobs, including its ordinary whole-unit
step (387 seconds); that different run is not a matched pressure control.

Ran the exact normal wrapper once on each tree, exclusively:

```
make -j1 suite SUITE=tests/suites/906-getcomputedstyle-with-many-container-rules.cpp
```

The archived clean main has its own normally compiled unit binary, not the
branch's binary. Both wrappers exit 0 with every original assertion intact:

| Tree | Task window: 2 / 4 / 8 / 16 / 32 rules (ms) | Nested: 4 / 8 / 16 / 32 rules (ms) |
| --- | --- | --- |
| reconciled branch | 4.114 / 5.154 / 6.493 / 8.957 / 12.535 | 4.728 / 19.524 / 7.369 / 13.050 |
| clean main 2ad04f9a0 | 3.788 / 4.596 / 5.765 / 8.403 / 12.462 | 4.496 / 24.065 / 7.966 / 14.963 |

Task controls: branch 21.137 ms (scale 2.114), main 22.965 ms (scale 2.297).
Nested controls: branch 1.229 ms, main 1.196 ms (both scale 1). These isolated
windows differ in process history from the late full-run failure. No
performance ratio, root cause or current-main full failure is inferred.

`gh run rerun 52996620070 --failed` refused the retry with a generic
workflow message; the direct rerun-failed-jobs API explains it: HTTP 403,
Resource not accessible by integration. Full workflow dispatch had already
failed with the same permission response. A documentation-only follow-up
records this discovery and requests one fresh normal push-triggered check;
no empty commit, label manipulation, altered workflow, relaxed test,
allocator override, forced collection or dangerous local whole-run repeat.
A later green run would show a pass, not retroactively explain this failure.

Generated detailed logs: `/tmp/bramble1638-final-ci-report.log`,
`/tmp/bramble1638-merged-906.log`, `/tmp/bramble1638-main-906.log`. The numbers
above preserve the evidence if those ignored logs disappear.

### Recurrence while verifying Phase 1804

On source `14738ba` (documentation-only checkpoint `9438f9c`), based on main
`01681e5b8a10eaee19db07d944896bc3eae82234`, exclusive ordinary `make -j1 test`
stops at the same assertion after **1033 PASSED markers / 1034 started tests**:
32 calls with 2 rules take **243.498 ms / 200 ms**, control **2.12969 ms**,
scale **1**, make exit **2**. This is a failed/aborted full normal native run,
not a pass; cross-origin checks later in the target did not run. The exact
906 source still matches main. The relevant production change in 1804 is only
the Internals default accessor, not StyleResolver or the timing harness, but
that fact alone is not a causal exoneration.

A single isolated rerun of the exact original normal suite wrapper passes:
task windows 2/4/8/16/32 rules **4.5517 / 5.58562 / 7.14523 / 9.79103 /
13.1462 ms**, control **25.335 ms**, scale **2.5335**; nested 4/8/16/32
**4.78991 / 27.6975 / 8.91564 / 14.596 ms**, control **1.34994 ms**, scale
**1**. This passing process history does not explain the whole-run failure.
No current-main whole-run reproduction, forced collection, allocator setting,
threshold change, suite reorder, skipped case or new process policy is added.
Phase 1804's independent browser/native API checks, normal corpora and
exclusive CLI sanitizer fuzz pass; none substitutes for full unit CI.

### Current-main whole-run control now reproduces the failure

Phase 1804's first final-head CI
[53093940934](https://github.com/kb019063-hue/jarvis-worker/actions/runs/53093940934)
on `1b5ac8cce7dfb86feacccc4847db3020383c8bb4` completes with 10 passed jobs,
1 failed and 11 policy-skipped. The failed ordinary whole-unit step is the
same original 906 assertion: **216.601 / 200 ms**, control **1.4555 ms**,
scale **1**, at 415 seconds. This run is not green, nor ready for landing.

One clean current-main normal whole-run control was then made, exclusively:
archive source `01681e5b8a10eaee19db07d944896bc3eae82234` under an ignored
build directory; copy only source-identical ordinary objects; freshly compile
main's original `DomObserverBindings.cpp` and original test translation unit;
run **the unmodified `make -j1 test` target**, no filter, reordering, memory
pressure intervention, forced collection, timing or allocator override. This
is neither the branch test binary nor a sanitizer build. Its binary SHA256:
`c95ee598bfadff3ec974db2c6693c27063fd753d0692671dec8a877a67583a02`.

**Clean current main fails the same assertion**: 32 calls with 2 rules take
**224.539 / 200 ms**, control **2.17353 ms**, scale **1**, make exit **2**,
after **1032 PASSED markers / 1033 started tests**. The one-test difference
from the branch prefix is its additional independent Phase 1804 suite. All
processes ended. No whole-local retry was made of the branch after its
failure. The current-main normal control is positive evidence that the
problem exists without the new Internals accessor. It does not establish a
root cause, prove a harmless timing fluctuation, explain earlier passes, or
replace the still-required full passing unit/sanitizer/deep landing run.

This supplies the previously missing local current-main whole-process
reproduction; it is not a main-branch GitHub CI run. Main's most recent own
push run 53073094433 is cancelled, not a reported 906 failure. The landing
session's latest report on watch #1798 separately records three lot timing
failures and one later lot ordinary-unit pass; that lot's sanitizer-unit job
was killed, so it did not land. Diagnosis or a policy change remains a
separate claim, not a hidden change inside the feature. The roadmap claim
stays draft/WIP pending owner disposition, with no threshold relaxation,
failed-head rerun loop or claim that isolated passes establish cause.

## What Phase 1810 read, in this record's own terms

`tests/suites/1810-…cpp` builds the state above in one process and times 906's
window after each step. After 250 pages built and dropped the window read
**894.43 ms with one collection counted inside it**, and the same window taken
again immediately after read **4.30 ms**. Heap size is not it (483k live cells:
4.7 ms, none collected inside), retained documents are not it (400 alive: 4.37 ms),
and the resolver is not it: with the automatic collector switched off the window
reads 4.74 / 7.13 / 12.42 ms at 2 / 8 / 32 rules, which is the growth Phase 906
was written to hold. #1638's own table is the same fact seen from the other side:
its control read 21-23 ms when the suite ran alone and 1.9-2.7 ms late in a
process — the instrument moved the wrong way with age, because it was never
measuring the machine.

## Reconciliation after Phase 1810 landed

The Phase 1804 failures and clean-main reproduction above are preserved as
historical measurements on `01681e5`, not an instruction to reopen the now
resolved measurement-window task. Phase 1810 independently diagnosed the
collector cost and landed its own bounded instrumentation change; Phase 1804
now inherits that change only by merging actual main `6fe8e8b`. Both the
original 221.058 ms reproduction and the independent 224.539 ms clean-main
control remain recorded. The sweep-cost follow-up stays in task 1810. New
feature verification on the reconciled tree remains separate and pending.
