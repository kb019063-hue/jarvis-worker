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
