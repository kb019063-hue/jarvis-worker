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

## Uninstrumented matched controls on the merged head

After the person chose **Confirm the allocator finding**, the sandbox was
replaced. Recovered all pushed files at `48c8e7cc2` (no source changes since
`216bc4d31`); the previous scratch binaries/logs were gone. Rebuilt this head
without startup/heap logging. Both runs below use the **same uninstrumented
binary** on glibc 2.36, two cores, 3,939 MiB RAM, no swap. An external Python
sampler reads `/proc/PID/{stat,status,fd}` and `/proc/meminfo` once a second
and associates samples with the suite names printed by the unchanged test
runner. It changes no suite or source. No heavy operation ran alongside.
The default arm explicitly unsets `MALLOC_ARENA_MAX`; the control sets it to
2. Both unset suite-shard/cut variables and run `make -j2 test` whole.

| measurement | default allocator | `MALLOC_ARENA_MAX=2` |
| --- | ---: | ---: |
| make status | 2 | 0 |
| elapsed seconds, external wrapper | 452.298 | 468.450 |
| sampled maximum process RSS, KiB | 3,843,336 | 3,806,724 |
| lowest sampled system MemAvailable, KiB | 0 | 0 |
| highest sampled process major faults | 27,787 | 57,237 |
| RSS at first sample of `html_parser_nesting_limit_holds_for_every_kind_of_element`, KiB | 3,795,740 | 3,778,168 |

The default arm failed in **worker_event_target_error_and_message_dispatch**,
`tests/test_suite.cpp:22617`, at the unchanged
`wait_for(js, "log.length >= 5 && !!onlyListenerErr && allCount === 3 && internalHandled")`.
Its two samples during that suite recorded 24,427 then 27,787 cumulative major
faults and zero MemAvailable. The two-arena arm passed **all 1,422 engine
suites** unsharded, followed by **114 cross-origin checks, zero failures**.
The branch now has more suites than the older diagnostic checkout; do not
compare 1,392 and 1,422 as results on the same tree.

Raw files in this sandbox: `build/bramble1638-{default,arena2}.log`,
`.jsonl`, and `.result.json`. Binary sources and assertions are unmodified;
only the sampler and logs are generated under ignored `build/`.

**What this confirms and what it does not:** the default-fail/two-arena-pass
outcome repeats without internal logging. However, the matched-phase RSS
samples are close, and **both** runs encounter severe memory pressure. The
new control does not confirm the earlier speculation that the arena limit
passes by substantially reducing RSS. Full-run fault totals cover unequal
amounts of completed work (one aborts; one finishes), not a work-normalized
performance comparison. Startup contention, allocation layout/scheduling,
and resource pressure remain candidates; this is not a proved root cause.
A further default-allocator repeat was attempted after the control (see
below); it was interrupted for sandbox health, not counted as a completed
failure or pass.

### Small retention census (diagnostic only)

A separate native probe, linked against the same engine objects after both
full arms finished, creates one owner interpreter and then 8, 32 and 64
workers sequentially. Each worker posts ready and closes; the owner waits for
ready, explicitly terminates/joins it, nulls its wrapper and drains tasks.
Each census runs two owner-agent collections, then uses the existing
`Heap::for_each_cell` API to count cells by agent and glibc `mallinfo2()` to
separate allocated and free arena bytes. No engine source is changed.

| completed/joined workers | owner-agent cells | other-agent cells | allocator used bytes, default |
| --- | ---: | ---: | ---: |
| 0 | 965 | 0 | 2,853,760 |
| 8 | 965 | 8,088 | 24,407,392 |
| 32 | 965 | 32,352 | 88,992,576 |
| 64 | 965 | 64,704 | 175,094,336 |

A second census at 64 was unchanged. With the two-arena setting the agent
cell counts were **identical** and used bytes at 64 were 175,095,024 (RSS
183,424 versus 183,604 KiB). This quantifies a standing-cell contributor,
not a new attribution of the full-suite failure and not a fix made by the
allocator setting. It is consistent with the already documented separate
agent/realm retention in [finding 499](../findings/499-the-context-was-ready-before-the-global.md),
[finding 605](../findings/605-the-packet-was-the-smaller-clone.md), and the
[existing GC/native-capture task](gc-leak-audit-native-capture-tracing.md).
Do not silently expand Phase 1638 into that lifetime audit or declare those
standing cells the sole cause of the worker deadline failure.

### Default repeat: interrupted under severe pressure

Ran the same binary again with the default allocator. The engine binary's
SHA-256 is `8c92bf45b753fc8344d0d00f330b6b2bc30ffbcf6fc701758946f942a671a41c`;
`build/cross_origin_test` is
`1513f5dfe2de1fec3de725911174a1fd8950194d43b2639b808073cfa3cd47de`.
The intervening commit `8b4c8682a` changed this task's notes only, not the
binary, test source, or engine source.

The repeat reached `worker_event_target_error_and_message_dispatch` at
464.4 seconds and had not printed a result by the sampler's last point at
503.065 seconds: **3,837,056 KiB RSS, zero MemAvailable, 119,296 cumulative
major faults, 13 threads, 23 file handles**. The process-output wait then
reported `deadline_exceeded`; a diagnostic shell request also timed out
while the worker suite remained the last printed test. Stopped the entire
process group with the process tool to avoid losing another sandbox.
Afterward the sandbox had 3,746 MiB available and no test/sampler remained.
No make result JSON was produced. The repeat is **INTERRUPTED**, not a
second assertion-failure result and not a green check. Its log and external
samples are `build/bramble1638-default-repeat.{log,jsonl}`.

**Current conclusion:** uninstrumented testing confirms a useful controlled
outcome (default assertion failure versus full two-arena pass), and the
repeat shows severe default-allocator process pressure/stalling again. It
does **not** establish a specific allocator bug, a large-RSS reduction, or a
correct worker/realm teardown fix. The small census shows retained cells in
retired agents under both allocator settings, linking a measured contributor
to an existing open lifetime audit, not proving that audit is the whole cause.
No default full pass, production worker fix, CI change, timeout increase,
pre-collection or suite exclusion is claimed. Further unrestricted default
full repeats risk making this small sandbox unresponsive; the next useful
investigation is a bounded allocation/startup profile or agent/realm lifetime
reproducer, with the original failing assertion preserved.

## Bounded startup/realm profile (reproducible source saved)

The person next chose **Continue bounded diagnosis**. Another replacement
sandbox recovered pushed `f0ef02b3c`; generated binaries were gone again.
The standalone reproducer is now saved as
[`tools/diagnostics/1638-worker-startup.cpp`](../../tools/diagnostics/1638-worker-startup.cpp),
claimed before implementation in `51b4943cd`. It does not link into or change
the engine, test runner, Worker, Heap or EventLoop. Its header gives the build
command using the Makefile's exact engine object list.

Build `make -j2 build/litebird`, compile the diagnostic as documented, then
run **each mode in a separate process**, first with `MALLOC_ARENA_MAX` unset
and then with it set to 2. Each process has 64 sequential constructions,
censuses at 0/8/32/64, and a 512 MiB RSS guard; the measured runs additionally
used an external `timeout 30s`. No full suite or memory-exhausting ballast is
used. `workers` waits for ready, terminates/joins, nulls the wrapper and
drains tasks. The other modes create/destroy an empty interpreter without
worker machinery. `agents-collected` collects only its own isolated ended
realm **before leaving that native agent**, with no escaping jobs/values;
it never sweeps another live agent.

All ten mode/allocator combinations exited 0, together in about 6.5 seconds
including compilation. `-Wall -Wextra -Werror` is clean. Missing, invalid and
extra arguments are rejected with status 2 (3/3 checks). Raw logs in this
sandbox are `build/1638-MODE-{default,arena2}.log`; the following stable counts
and representative resource/timing measurements survive in this task.

At 64 constructions, before any trim (the owner stays at **965 cells**):

| mode | other-agent cells, both allocators | default RSS, KiB | default allocator-used bytes |
| --- | ---: | ---: | ---: |
| `workers` | 64,704 (1,011 per worker) | 183,608 | 175,096,272 |
| `realms` (same native agent, owner collections) | 0 | 98,408 | 3,027,168 |
| `agents` (fresh native agent, no final collection there) | 62,016 (969 per agent) | 174,204 | 166,735,568 |
| `agents-collected` (same setup, collect before leaving) | 0 | 17,028 | 2,918,224 |

The two-arena arm gives identical cell counts: RSS 183,728 / 98,152 /
174,204 / 16,996 KiB respectively. It does not remove the foreign-agent
retention. A second census after 64 changes no cell count.

### Two effects isolated, not a production fix

1. **Agent-local collection/lifetime is a concrete retained-cell mechanism.**
   Plain ended interpreters reproduce it without Worker messaging or OS
   threads; collecting that ended realm while still in its native agent
   removes the retained foreign cells. Source agrees:
   `Heap::collect_garbage` uses `Heap::current_agent()` and marks cells of
   other agents as not its own to judge; owner-agent collections cannot sweep
   them. `worker_thread_main` enters a new agent but has no final collection
   after all agent-owned state is destroyed. This narrows the census's
   retained-cell cause beyond an opaque allocator hypothesis. It does not
   prove this is the only contributor to the full-process failure.
2. **Free allocator pages are a separate RSS contributor.** The same-agent
   `realms` arm has no extra live cells after collection, but glibc reports
   **85,380,896 free arena bytes**. The isolated `realms-trimmed` arm repeats
   that work and calls `malloc_trim(0)` only after each diagnostic census:
   at 64 its RSS changes **98,356 → 16,016 KiB** (default),
   **98,400 → 16,060 KiB** (two arenas), while the cell count and
   3,027,168 allocator-used bytes stay unchanged. This directly distinguishes
   allocator-held free pages from retained engine cells in this small case.
   It is **not** a recommendation to pre-collect or trim the full test runner.

### Startup cost in the bounded case

For the last 32 workers, ready latency (construction call through delivered
ready message) has median **3.472 ms default / 3.413 ms two arenas**;
whole create/ready/join medians are **3.496 / 3.424 ms**. The default arm's
largest whole-step sample in that group is 4.864 ms and the two-arena arm's
5.846 ms. These are small-run observations, not a speedup claim. The profile
does **not** reproduce a five-second startup wait under these bounded
conditions. `agents-collected` takes a median 0.926 / 0.946 ms for its two
isolated collections; that is measured control work, not a cost promise for
real Worker teardown with callbacks, ports, modules or nested workers.

**Remaining boundary:** the memory-retention mechanisms above are isolated;
the full-run stall's exact lock/allocation/page-fault path is still not.
A safe production agent-retirement change would need to prove callbacks,
pending error/message deliveries, nested agents, module graphs and every
agent-owned root are quiescent before reclamation, with its own lifetime
and sanitizer tests. Do not turn the isolated native-agent control into an
unconditional Worker teardown sweep. That broader work belongs to the
existing GC/lifetime task, not silently to the bounded shadow-root feature.
PR #1638 remains draft/WIP. No full tests were repeated during this bounded
profile, and no corpus/differential/sanitizer/fuzz result is added by it.

## Isolated concurrent startup trace: a bounded late-delivery reproduction

The person then chose **Trace the remaining stall**. The standalone native
probe now has a controller-only `concurrent` mode (32 joined warmup workers,
then eight concurrent workers). Saved controller:
[`tools/diagnostics/1638-worker-trace.py`](../../tools/diagnostics/1638-worker-trace.py),
claimed before implementation at `b010f0878`; implemented/tested at
`5c943cb16`. It builds **scratch copies only** of `Worker.cpp`,
`JsInterpreter.cpp` and `JsOps.cpp` under ignored `build/bramble1638-trace/`.
Scope timers record inclusive wall time, thread CPU, page faults and context
switches around constructor/installer stages, the startup mutex wait, and
owner message dispatch. Thirteen installer-call sites must match the source
shape; a mismatch fails closed. The native driver compiles with
`-Wall -Wextra -Werror`; the copied engine files retain their existing unused
function warnings. The engine's production files/objects and test runner are
not changed or replaced.

### Isolation and reproducibility

An administrator provisions a **new empty** dedicated cgroup
`/sys/fs/cgroup/bramble1638-probe`, with `memory.max=536870912` (512 MiB),
`memory.swap.max=0`, and `memory.oom.group=1`. The controller refuses a wrong
limit or a populated group. Only its child enters the group. Parent cgroup
settings and existing processes are untouched. Where sibling migration
requires explicit sudo, the child immediately drops to `SUDO_UID/SUDO_GID`
**before executing the probe** (measured UID 1001); the controller performs
no automatic sudo. Provisioning example, not a parent-cgroup change:

```sh
sudo mkdir /sys/fs/cgroup/bramble1638-probe
sudo sh -ec 'echo 536870912 > /sys/fs/cgroup/bramble1638-probe/memory.max;
  echo 0 > /sys/fs/cgroup/bramble1638-probe/memory.swap.max;
  echo 1 > /sys/fs/cgroup/bramble1638-probe/memory.oom.group'
make -j2 build/litebird
python3 tools/diagnostics/1638-worker-trace.py build
sudo python3 tools/diagnostics/1638-worker-trace.py run --allocator default
sudo python3 tools/diagnostics/1638-worker-trace.py run --allocator arena2
sudo python3 tools/diagnostics/1638-worker-trace.py run --allocator default --pressure
sudo python3 tools/diagnostics/1638-worker-trace.py run --allocator arena2 --pressure
sudo rmdir /sys/fs/cgroup/bramble1638-probe
```

The `--pressure` arm waits until **all eight Worker constructors return**,
then sets only the child's `memory.high` to half its warmup charge (about
43.7 MiB here). Six seconds later it restores `max`. The hard ceiling stays
512 MiB. A 30-second external controller watchdog kills only the child's
cgroup on overrun; a `finally` block releases pressure and reaps the child.
This is a deliberately synthetic kernel-throttling control, **not** an
ordinary full run, and not a claim that the old sandbox had the same
`memory.high` setting. The native probe separately records the unchanged
five-second observation and a later recovery window: a recovery does **not**
turn the first observation into a pass. JSON explicitly distinguishes
`original_window_satisfied` from `recovered_all_eight` and records source
hashes and cgroup events. Only procedure completion uses process status 0.

### Measured final four-arm trace on `5c943cb16`

| arm | original five-second window | all eight delivered after release | recovery elapsed, ms | sampled maximum cgroup charge, bytes |
| --- | --- | --- | ---: | ---: |
| default, no synthetic pressure | satisfied | yes, sum 36 | 32.399 | 114,315,264 |
| two arenas, no synthetic pressure | satisfied | yes, sum 36 | 34.027 | 113,025,024 |
| default, synthetic pressure | **not satisfied**, done 0 | yes, sum 36 | 7,010.789 | 113,725,440 |
| two arenas, synthetic pressure | **not satisfied**, done 0 | yes, sum 36 | 7,020.587 | 112,295,936 |

A previous four-arm trial after the same activation-boundary adjustment
showed the same pass/pass/late/late outcome. The final default pressure arm
incremented the cgroup's `high` event counter by **110**, the two-arena arm
by **74**; neither incremented `max`, `oom`, or `oom_kill`. Both no-pressure
arms had zero new `high` events. Whole process times were 0.239 / 0.192 /
7.204 / 7.183 seconds. System MemAvailable stayed above 3.5 GiB in the
post-run sample, with no test/controller left running. This avoided the
previous sandbox-wide collapse.

Largest observed stage spans (inclusive; **do not sum nested stages**):

| span | default baseline wall, microseconds | default pressure wall / CPU, microseconds | two-arena pressure wall / CPU, microseconds |
| --- | ---: | ---: | ---: |
| worker interpreter constructor | 4,712 | 6,052,572 / 1,049 | 6,064,103 / 4,410 |
| intrinsics installation | 2,295 | 6,050,747 / 1,049 | 6,061,316 / 1,021 |
| object built-ins installation | 480 | 6,049,620 / 1,049 | 6,059,694 / 1,021 |
| another worker waiting for startup mutex | 25,279 | 6,068,597 / 18 | 6,084,610 / 5 |

The slow object-installer span had 3 major faults in the default pressure
arm and 1 with two arenas. All eight owner-dispatch spans appeared, and their
largest times after pressure release were only 67 / 76 microseconds. The
records therefore locate a **reproducible pressure-induced stall path**:
interpreter/intrinsics setup blocks with very little thread CPU while it
holds the intentionally serial worker-init mutex; other startups queue; the
five-second observation sees no messages, but all messages arrive after the
pressure is lifted. In this bounded control the messages are **late, not
lost**, and this is not a CPU-bound infinite JavaScript loop.

### What is now diagnosed, and the remaining limit

This controlled reproduction ties a concrete memory-pressure/startup-mutex
convoy to the same *kind* of wait failure seen in the old full process,
without exhausting host RAM. Combined with the original full-run
page-fault/RSS evidence and the separate retention controls, it is a more
specific failure model than "flaky worker timeout." It also shows that
`MALLOC_ARENA_MAX=2` is **not** a general fix: both allocators miss the first
window under this explicit pressure.

It still does **not** capture the original full-run failing thread at these
exact sites: the original instrumentation stopped around constructor
readiness, and artificial `memory.high` throttling differs from the old
sandbox's global reclaim pressure. Do not claim the old failure's complete
causal chain is proved, remove the startup mutex (it protects shared
initialization), raise/waive the original wait, or count the recovery as a
green unit suite. There is no production Worker/Heap/EventLoop, collector,
CI policy, or assertion change. A lifetime/reclamation fix still needs its
own quiescence and regression proof. The bounded shadow-root PR remains
draft/WIP and its remaining corpus/differential/sanitizer/fuzz checks remain
unrun. The cgroup is restored and removed after this experiment.

Raw trace logs and JSON are generated at
`build/bramble1638-trace/{default,arena2}-{baseline,pressure}.{log,json}`;
the controller and native source are committed so a new sandbox can rebuild
them. Python syntax, three source-shape guard cases and three CLI rejection
cases pass, as do documentation shape, source-list checking and whitespace.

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

## Ready-worker discrimination: kernel throttling, not only startup serialization

The person selected **Continue bounded diagnosis**. Claimed at `d6b89f73f`,
then extended the same two standalone diagnostics, without editing production
sources. `run --wave ready` creates eight workers that install a handler and
post a ready marker. All eight ready markers must reach the owner **before**
pressure activation. The owner then blocks on a second controller gate; the
controller sets `memory.high`, acknowledges the gate, and only then does the
owner send numbers 1 through 8. Each worker echoes its number and closes.
The startup arm is unchanged in purpose; neither arm bypasses the real worker
initialization mutex. Use the provisioning/build commands above, then:

```sh
# Each run is a fresh process, run one at a time, not alongside full tests.
sudo python3 tools/diagnostics/1638-worker-trace.py run --wave ready --allocator default
sudo python3 tools/diagnostics/1638-worker-trace.py run --wave ready --allocator arena2
sudo python3 tools/diagnostics/1638-worker-trace.py run --wave ready --allocator default --pressure
sudo python3 tools/diagnostics/1638-worker-trace.py run --wave ready --allocator arena2 --pressure
```

The controller now also samples only its child's `/proc/PID/task/TID/wchan`
(read-only; no ptrace or signals). Native driver spans cover sending the
numbered wave, joining workers, and destroying the owner. Kernel PSI files
are absent in this sandbox; `before_pressure` / `after_pressure` are **null,
not zero**. `memory.events` and per-thread wait-channel observations are
available. Wait-channel sample counts are observations, **not** durations or
full kernel stacks; `0` can mean running or unavailable and is not classified
as CPU work.

### Timing semantics corrected and made explicit

The real suite's `wait_for` checks a five-second loop condition, but its
`tick`, `run_microtasks`, and `eval` calls can block; it also checks the
predicate once after the loop. Thus a **true helper result does not establish
completion within five wall-clock seconds**. The earlier
`original_window_satisfied` field records that helper-style result, not a
strict deadline. The earlier pressure results were false and remain false;
the prior wording must not be read as a claim that this helper enforces a
hard deadline. No production helper or assertion was changed.

Native `TRACE_FIRST_WINDOW` now labels that result `helper_satisfied` and
separately reports `end_to_end_within_five_seconds`, measured elapsed time,
and `submit_ms`. JSON preserves `original_window_satisfied` for the helper
result and adds `end_to_end_within_five_seconds`. The ready-arm elapsed time
includes the activation ACK and synchronous send loop, which precede the
helper; startup-arm time includes constructor calls as before. The end-to-end
field conservatively records the time the driver observes the count, not an
independently timestamped instant of the final message. It is diagnostic only.

### Final eight-arm measurements

Final diagnostic-source SHA256 identifiers (the build's `source_head` is the
claim commit; these hashes identify the edited sources actually measured):

- Python: `57e335e7f6338d41be32f314e663e303914182826216fc04f9c7e1c6d919a943`.
- Native: `27eedd38cabca4ba2a303563a3304bf4c2cfede5c4ab3ccc1f624b0ffe7ed503`.

All eight runs exited 0, recovered all eight values with sum 36, and ran as
UID 1001 under the same 512 MiB/swap-zero cap. No `max`, `oom`, or `oom_kill`
event occurred. Largest sampled charge was **114,012,160 bytes**. Pressure
is held for **up to** six seconds: an earlier process exit releases it in
cleanup. No parent-cgroup setting was changed.

| wave / allocator / pressure | first observed done | helper result | observed end-to-end <=5s | first observation, ms | recovery, ms | new high events |
| --- | ---: | --- | --- | ---: | ---: | ---: |
| startup / default / none | 8 | true | true | 31.716 | 31.739 | 0 |
| startup / two arenas / none | 8 | true | true | 31.594 | 31.619 | 0 |
| startup / default / synthetic | 0 | **false** | false | 5,002.601 | 6,098.958 | 51 |
| startup / two arenas / synthetic | 0 | **false** | false | 5,001.448 | 6,062.244 | 51 |
| ready / default / none | 8 | true | true | 5.491 | 5.510 | 0 |
| ready / two arenas / none | 8 | true | true | 5.818 | 5.840 | 0 |
| ready / default / synthetic | 8 | true | true | 6.562 | 6.603 | 0 |
| ready / two arenas / synthetic | 8 | **true** | **false** | 8,059.095 | 8,059.121 | 68 |

The final default-ready synthetic arm incurred **no new high event** before
exiting; lowering the threshold alone does not guarantee a charge/throttle on
a short path. It is not a matched-throttle negative proof. Earlier ready
trials, with the same policy, varied: default sometimes delivered in about
6 ms but spent roughly 2–4 seconds before process exit; two arenas repeatedly
spent about 4 seconds in submission. A preliminary two-arena ready trial
returned helper=true at about 8 seconds too. These are allocation/scheduling
sensitive observations, not a claim of a stable allocator speed advantage.

### Discriminating trace evidence

- **Startup/default:** thread 11979 spent **6,066,994 microseconds wall /
  4,304 CPU** in interpreter construction; its object-builtins span was
  **6,062,609 / 496**. The same thread was sampled **62 times** sleeping in
  `mem_cgroup_handle_over_high` from controller-relative 0.173 to 6.082 s.
  Another worker's longest recorded init-lock wait was 2,020,602 / 20.
- **Startup/two arenas:** thread 12020 spent **6,039,835 / 424** in construction,
  and was sampled **61 times** in `mem_cgroup_handle_over_high` between
  0.175 and 6.082 s. Other workers' init-lock waits reached
  **6,056,968 / 5**. Both startup slow constructors had **zero major faults**
  in this trial: disk-backed major faults are not required for this synthetic
  over-high throttle. The owner remained able to make its first done=0
  observation near five seconds while the startup thread was still delayed.
- **Ready/two arenas:** all eight ready messages were delivered in **36.119 ms
  before pressure**. There is no interpreter startup in the subsequent
  numbered-message window. Yet owner thread 11809 took **4,020,787 / 423**
  in `owner-send-wave` (2 minor faults, 0 major) and was sampled **39 times**
  in `mem_cgroup_handle_over_high` over 0.234–4.068 s. An owner-dispatch span
  then took **4,026,905 / 78**, with the owner waiting on a futex in samples
  while two worker threads were separately sampled in over-high sleep.
  The inclusive dispatch span alone does not identify which shared lock or
  allocation caused that second delay. The first helper result was true
  although the end-to-end observation took **8,059.095 ms**.
- Driver shutdown and owner-destruction spans in these final pressure arms
  were all below 100 microseconds; the long final two-arena ready spans are
  before recovery, not an inferred teardown stall. Nested spans overlap and
  must not be summed.

**Conclusion for this control:** this is not a whole-process stop or an
intrinsically six-second object-builtins algorithm. The kernel's over-high
throttle directly delays a particular allocating thread. During startup that
thread can hold the initialization mutex and amplify the delay to queued
workers. But startup serialization is **not necessary** for pressure-delayed
submission/dispatch: already-ready workers also show a multi-second path.
Changing/removing that mutex alone is therefore not a justified general fix.
The synthetic delay is not evidence of lost messages; all final runs recover.

**Remaining causal limit:** `memory.high` is an explicit artificial throttle,
not the global near-OOM/reclaim setting of the original full run. These
samples identify its kernel wait path, not a captured wait path from the old
failure. They neither prove the old run slept in this function nor choose a
safe lifetime/reclamation fix. No production Worker/Heap/EventLoop, original
wait/expectation, allocator policy or CI policy changed; no full-run readiness
claim is made. Further causal work would need evidence from a safely bounded
approximation of the original pressure mechanism, not merely more repetitions
of this same over-high experiment.

### Safety/checks and artifacts

An initial pilot tried to read the unavailable PSI file after spawning and
failed before entering cleanup. Only the diagnostic child remained blocked
at its gate; it was immediately killed via the dedicated group's `cgroup.kill`.
No other process was moved or killed. The controller now reads optional PSI
before spawning and encloses spawning/selector registration in its cleanup
boundary. Eight small guard/fault-injection checks pass: unique/missing/
duplicate source shapes, absent PSI, permission errors not masked as absent,
wrong cap/populated-group refusal before spawn, and injected selector-setup
failure after spawn restoring high=max, killing/reaping the child and closing
its streams. Invalid wave, allocator and native-mode CLI cases are rejected.
Python syntax, strict native rebuild, docs/source-list and whitespace checks
pass. The original five lifetime-mode paths are unchanged.

Final logs/JSON remain generated under `build/bramble1638-trace/`; earlier
ready repetitions are under its `ready-repeats/` subdirectory. No large raw
trace artifacts are committed. After completion the empty diagnostic group
was restored/removed; no job remains running. Post-run system MemAvailable
was about 3.6 GiB. PR #1638 remains draft/WIP with its ordinary full run and
remaining feature-specific verification pending.

## Capped direct-reclaim control: negative reproduction without over-high sleep

The person selected **Investigate the remaining causal gap**. Claimed at
`26f465b6d`, then extended only the standalone diagnostic sources. A replacement
sandbox had the pushed files over the old Git base: verified all 289 remote
changed paths byte-for-byte before restoring HEAD/index to the existing
branch, without overwriting any working files. Fresh `make -j2 build/litebird`
and scratch tracer builds completed before memory experiments began.

### A different, safely bounded pressure mechanism

New mutually exclusive flags:

- `--reclaim`: keep `memory.high=max`; touch **256 MiB anonymous ballast**
  and a **256 MiB regular-file working set** under the existing 512 MiB cap.
- `--reclaim-tight`: same file working set, **352 MiB anonymous ballast**.
  These are the only two permitted ballast sizes, not an arbitrary memory
  stress option. A pre-load guard rejects RSS + ballast + 32 MiB above 512 MiB.
- Neither may be combined with `--pressure` (the separate over-high control).

The native driver creates a unique regular file under ignored
`build/bramble1638-trace/`, unlinks it immediately, rejects tmpfs/ramfs, writes
one byte per 4 KiB page, synchronously flushes the initial dirty working set,
then makes the mapping read-only and drops its PTEs. Initial preparation is
**outside** the message timing interval. A background reader then touches
one page per 4 KiB through 1 MiB chunks with a 10 ms pause between chunks:
**at most 512 MiB scanned and at most six seconds**. The driver stops and
joins this reader on recovery, unmaps the load, then performs normal shutdown.
The preparation also writes at most 256 MiB of file-backed pages per run.
No large fixture remains, even if the process is killed.

Only the real probe enters the dedicated capped group, explicitly dropping
sudo privileges before exec as before. No helper memory is charged to another
sandbox group. The file cache provides reclaimable headroom instead of
intentionally requesting unswappable anonymous OOM. The 30-second external
watchdog still bounds setup/measurement/cleanup. Parent limits stay unchanged.

For startup, load preparation precedes the eight constructors; for ready,
all eight ready messages arrive before load preparation. `TRACE_RECLAIM_ACTIVE`
marks the beginning of the paced reader. The controller records read-only
`memory.stat`/event/high snapshots there and at first observation/recovery,
in addition to per-sample data. Reclaim samples use a 20 ms select timeout
(the prior controls retain 100 ms). Milestone receipt/sampling can lag the
native marker; kernel counter snapshots are not atomic per-allocation traces.

After provisioning/building as above, run each command separately with both
`--allocator default` and `--allocator arena2`:

```sh
sudo python3 tools/diagnostics/1638-worker-trace.py run --allocator default
sudo python3 tools/diagnostics/1638-worker-trace.py run --allocator default --reclaim
sudo python3 tools/diagnostics/1638-worker-trace.py run --allocator default --reclaim-tight
# Repeat the three commands with --wave ready, then with the other allocator.
```

The final two fixed profiles were chosen before the matrix, not increased
until an assertion failed. A preceding moderate-profile pilot delivered all
eight in 42.185 ms while recording actual direct reclaim. No whole default
suite or further resource escalation followed this finite matrix.

### Final 12-arm matrix

All **12 procedures exit 0**, helper=true, observed end-to-end <=5s,
all eight delivered with sum 36. `memory.high` was **max in every sample and
milestone**, with **zero new high/oom/oom_kill events** in all arms. All
probes ran as UID 1001. The reclaim arms reached the hard cap (maximum sampled
charge 536,870,912 bytes); their positive `max` events are expected allocation
limit/reclaim encounters, **not** OOM or lost-message results.

The page-counter columns below are changes from `TRACE_RECLAIM_ACTIVE` to
`TRACE_RECOVERY`, **excluding initial file population/writeback**, or from
the warmup gate for no-load baselines. Thus the positive counters are not
merely evidence that pressure happened before measurement. They cover all
threads in the child, including the cache reader, not just Worker allocations.

| wave | allocator | ballast MiB | first observed all-eight, ms | direct scan pages | file refault pages |
| --- | --- | ---: | ---: | ---: | ---: |
| startup | default | 0 | 28.710 | 0 | 0 |
| startup | default | 256 | 39.468 | 6,182 | 800 |
| startup | default | 352 | 34.822 | 6,200 | 800 |
| startup | two arenas | 0 | 28.883 | 0 | 0 |
| startup | two arenas | 256 | 34.377 | 5,894 | 800 |
| startup | two arenas | 352 | 29.600 | 5,837 | 800 |
| ready | default | 0 | 5.615 | 0 | 0 |
| ready | default | 256 | 6.103 | 228 | 256 |
| ready | default | 352 | 6.042 | 246 | 288 |
| ready | two arenas | 0 | 6.099 | 0 | 0 |
| ready | two arenas | 256 | 5.723 | 171 | 256 |
| ready | two arenas | 352 | 6.573 | 244 | 260 |

The tight arms' largest sampled anonymous charge was **482,091,008 bytes**
(about 459.76 MiB, 90% of the cap), leaving roughly 50 MiB for file cache and
kernel charge. Active-window direct steal counts were about equal to direct
scan counts; per-CPU/non-atomic snapshots can differ slightly. Major-fault
changes were 0–1 during the measured loaded windows, versus 0 in baselines.
The final reader scanned only **1–3 MiB** before successful recovery stopped it;
this is not a claim of six seconds of sustained churn in each short wave.
Preparation accounted for most whole-procedure time (roughly 0.6–1.4 seconds
in loaded runs). Read-only wait samples include dirty-page/writeback waits
in preparation, but **no `mem_cgroup_handle_over_high` sample** in any arm.
This is a real local direct-reclaim/refault control, not the earlier forced
multi-second over-high sleep.

### What this changes, and what it does not establish

This control **does not reproduce the worker wait failure**. Even at the cap
with measurable direct reclaim during the wave, startup completes in
29.6–39.5 ms and already-ready dispatch in 5.7–6.6 ms under both allocators.
The over-high result must therefore not be promoted into a claim that
ordinary reclaim inherently causes a multi-second Worker stall. Reaching a
memory cap and observing page scans alone are insufficient to reproduce it
with this working set.

Conversely, this does **not** exonerate memory pressure in the old full run:
the original was a much larger, long-lived JS/realm/allocator working set with
near-zero sandbox MemAvailable, rather than 352 MiB of inert anonymous ballast
plus readily reclaimable file cache. This trial had about 10% reclaimable/
kernel headroom, not an attempt to drive anonymous memory to the OOM edge.
Its pressure is local to a small memcg; executable/shared-page cache charging
and global reclaim differ from the old sandbox. Refaults largely belong to
the deliberate cache reader; the precise old blocked allocation/lock/fault
still has not been captured. There is no proof that a specific allocator,
mutex edit, collection, or timeout change fixes the old failure.

This finite bounded comparison is now complete. Do not repeat the whole
memory-exhausting default run or silently make the control more destructive
in search of a failure. The original full-run blocker remains open; these
negative controls and the earlier positive over-high controls are diagnostic
evidence, **not substitutes for full verification**. Production Worker/Heap/
EventLoop sources, assertions, allocator policy and CI settings are unchanged.

### Checks and durable evidence

Final measured diagnostic SHA256 values (build `source_head=26f465b6d` is the
claim; these hashes identify the exact edited sources in every final arm):

- Native: `9c858ba09928b7096ad226669ff7be3182a52ff341ee5a1394353bb59285bf1e`.
- Python: `3ba4d1b226f6ef12950ffe8a8b7d29ac281a4d347057cacaec379730d632b9c2`.

Fresh engine build and native `-Wall -Wextra -Werror` driver link pass.
Ten lightweight guard/fault-injection checks pass: unique/absent/duplicate
source shape, optional PSI, permission errors not hidden, stat parsing,
wrong cap/populated refusal before spawn, injected post-spawn selector failure
cleanup, and simulated watchdog kill/reap/stream closure. Eight CLI negative
cases pass, including all three mutually exclusive load pairs and rejection
of reclaim on a non-concurrent native mode. Python syntax, source-list and
whitespace checks pass. Incremental docs checking (`check_docs.py --base HEAD`)
passes. The default check against newly fetched `origin/main` fails on 73
existing rule lines missing from this branch's older `AGENTS.md`/`docs/rules/`;
`--base origin/main --kept HEAD` reproduces that failure on the pre-increment
commit, and neither rule file is edited here. This is additional readiness
debt, not a reason to claim the default docs check passed or to overwrite
unrelated rules during the measured experiment. The five older lifetime-mode
paths are unchanged. No full test/own sanitizer/fuzz/remaining corpus run is claimed.

Generated evidence is in
`build/bramble1638-trace/{default,arena2}-{baseline,reclaim,reclaim-tight}[-ready].{log,json,summary}`.
The table and source identifiers above preserve the results if generated
files are lost on another sandbox replacement. Raw large artifacts are not
committed. The dedicated cgroup is restored/removed after the experiment;
parent `memory.max=3997061120` and high/max/OOM event counters remain unchanged
(all zero). Post-run system MemAvailable is about 3.6 GiB. All jobs are stopped;
PR #1638 stays draft/WIP.
