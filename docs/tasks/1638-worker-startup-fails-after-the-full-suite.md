# Worker startup fails after the full suite but passes alone

**Still open:** diagnose and fix the full-process/order-dependent failure of
`worker_concurrent_startup_nested_and_clean_shutdown` at
`wait_for(js, "done === 8")`, without increasing its timeout, dropping it, or
requiring a preceding suite. The first section creates eight data-URL workers,
each posts its number and calls `self.close()`; the parent waits for eight
messages. Why a message/count is missing is not yet diagnosed.

Measured while verifying Phase 1638 in an exclusive 2-core, 3.9 GiB sandbox:

- Changed code `c37e0c649`: two separate `make -j2 test` attempts stop at the
  same assertion in `tests/test_suite.cpp:22662`, make exit 2. The dedicated
  shadow-root/GC suite and preceding suites pass.
- Clean detached base `f9b09149aa3175d2dc0d847914061b6ee317877d`: fresh build and
  `make -j2 test` stop at the **same** assertion, make exit 2. `git status
  --short` in the control checkout is empty. It contains no Phase 1638 code.
- `make -j1 suite SUITE=worker_concurrent_startup_nested_and_clean_shutdown`
  passes alone on both changed and base code, about 2 seconds each.
- No other heavy build/test ran beside any of those runs. No source,
  expectation or timeout was changed for the control.

This proves the observed full-run failure is not unique to Phase 1638; it
**does not** prove a root cause. The same base's CI run `52494435469` passed,
so this is not a claim that `main` is globally broken or that it should be
reverted. Compare the full-run and isolated event/worker/GC lifetime behavior,
including delivery after `self.close()`, rather than treating the isolated
pass as a passing full run.

## Diagnostic investigation (Bramble, after the person asked to diagnose)

Wheatear's board comment `8187069808` reports similar full-run-only
worker/websocket failures on another clean-main checkout, with isolated and
stretch passes. This corroborates a symptom family, not its cause, and is not
a substitute for this task's required ordinary full run.

Two further ordinary full runs used a detached diagnostic copy of `91c67fe67`.
Only logging and separately evaluated assertion operands were added there;
no timeout, expected value, suite order or selection was changed. Neither is
counted as a verification pass, and the instrumentation is not in PR source.

- First diagnostic run: eight-worker section reached `done=8`, `sum=36`, and
  the nested/cleanup sections passed; the process then failed the module-worker
  graph wait. Log `/tmp/bramble-worker-diag1638.log`.
- Second diagnostic run: eight-worker section again reached `done=8`,
  `sum=36`. Monotonic timestamps put the first worker start at 1429194 ms and
  the last of the eight message-dispatch entries at 1429342 ms. It then
  failed the nested-worker reply wait. The parent worker's thread entered at
  1429371 ms but no interpreter-ready entry appeared before the assertion.
  Log `/tmp/bramble-worker-diag2-1638.log`.

The changed failure location means the original eight-message failure is not
yet explained; logging itself can perturb scheduling. The second trace
narrows a later failure to the region before interpreter startup finishes,
not to an observed lost posted message. A further diagnostic run traces the
startup phases and heap-collection lock/teardown boundaries. No production
worker fix or test relaxation has been made.

A resource sample during the first run's deep-nesting prefix showed 3,777,924
KiB RSS and only 42 MiB reported available out of the sandbox's 3,939 MiB,
with no swap. At that sample the process had 13 threads and 27 file
handles (limit 1024). This is evidence of memory pressure during the prefix,
not proof that memory pressure caused the worker assertion.

## Files

`tests/test_suite.cpp` (existing worker suite), `src/js/Worker.cpp`,
`src/js/EventLoop.cpp`, `src/js/Heap.cpp`; these are investigation starting
points, not a proved attribution. Preserve the original assertion.

## Described in

[Phase 1638](../phases/1638-element-internals-shadow-root.md), regression
verification. PR #1638 comments 8182711022 and 8182899156 recorded the first
failure/isolated pass and repeated failure before the base comparison.

## Note

No worker fix is included in Phase 1638. That PR remains draft/WIP and does
not claim full verification or readiness. Its remaining corpus/differential,
focused sanitizer and exclusive fuzz checks were not started after the
full-test blocker. A complete ordinary run remains required before handoff;
no suite sharding, skips, exclusions or expectation changes stand in for it.
