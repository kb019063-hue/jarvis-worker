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
not to an observed lost posted message.

The third full diagnostic run added startup lock phases and heap-collection
boundaries (`/tmp/bramble-worker-diag3-1638.log`). The eight-worker and nested
sections passed; the module graph wait failed with
`[moduleReply, unsupportedReply, liveReply, moduleError, unsupportedError,
liveError]` still `[null,"",null,"","",""]`. Startup for `/entry.js` acquired
`worker_init_mutex` at 1874469 ms and completed at 1874934 ms; `/live_entry.js`
then acquired it, and `/star_entry.js` was still waiting. No message-posting
entry from these three appeared before the assertion. There was no overlapping
heap collection in this interval; the preceding explicit page collection
finished at 1865469 ms (about 2.14 seconds for that collection). Thus this trace
shows delayed/incomplete startup, not a delivered message with a wrong value;
it does not yet identify what inside startup is slow or blocked.

The **same instrumented binary** passed both the original worker suite and
the module graph suite, each alone, via `tools/ci/one_suite.py` (combined
command about 0.36 seconds). For the isolated module suite, all three workers
started at 1898064 ms and all three messages had dispatch entries by
1898080 ms. The module results and error strings matched all original asserts.
Log `/tmp/bramble-worker-diag-isolated1638.log`.

No production worker fix or test relaxation has been made.

A resource sample during the first run's deep-nesting prefix showed 3,777,924
KiB RSS and only 42 MiB reported available out of the sandbox's 3,939 MiB,
with no swap. At that sample the process had 13 threads and 27 file
handles (limit 1024). This is evidence of memory pressure during the prefix,
not proof that memory pressure caused the worker assertion.

### Allocator control: a full pass, not yet a proved cause

Without rebuilding or changing a source file after the third failure, ran
`MALLOC_ARENA_MAX=2 make -j2 test` in that **same detached diagnostic checkout**
(`91c67fe67` plus the logging above). This changes glibc's allocator arena
limit, not a test timeout, expectation, suite selection or order.

It exited **0**: **all 1,392 engine suites** passed in one unsharded process
(347 seconds), then **114 cross-origin Window/Location and MessageChannel
checks, zero failures**. The eight-worker section was `done=8`, `sum=36` and
the module section returned all expected records with empty error strings.
Log `/tmp/bramble-worker-arena2-1638.log`.

At a sample after the deep-nesting prefix, the control process had 1,692,600
KiB RSS, high-water RSS 2,733,608 KiB, 12 threads and 19 file handles; the
sandbox reported 2,020 MiB available. These are point-in-time samples, not
matched-phase peak comparisons. They must not be turned into a precise
memory saving or performance claim.

**Interpretation:** allocator-sensitive long-process resource behavior is now
a concrete lead. Three default-allocator instrumented full attempts failed
at varying worker startup/reply waits, whereas the unchanged binary with
the two-arena limit passed whole. This is one intervention/pass, not proof
that arena retention, fragmentation, lock contention, memory pressure, or a
worker race is the root cause; the allocator can also perturb scheduling.
Do not yet add the environment variable to the Makefile/CI, alter worker
code, or call the original assertion fixed on this evidence alone.

**Next controlled check:** remove the diagnostic instrumentation, repeat the
whole suite under the ordinary allocator and under the two-arena limit with
resource counters at matching phases; if the contrast repeats, isolate the
retained allocations/startup hotspot. No sharding, pre-collection, timeout
increase or assertion change should stand in for this. The merged PR head
also needs its own verification: `216bc4d31` merged current main `6ac3139e6`
after the claim checker reported a task-board conflict. Its only manual
conflict resolution retained this worker task and accepted main's removal
of the independently completed CSSOM task; the diagnostic runs above remain
on their stated older tree, not on the merged head. Documentation shape and
the focused claim check pass after that merge.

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
