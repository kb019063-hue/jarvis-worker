# Phase 1499: the active scope stack is measured

## What was wrong

`docs/tasks/the-tree-walkers-per-iteration-cost-is-measured-since-phase.md`
listed, second of four after Phase 1459: *"`EnvScope` still updates the
active scope stack per call (two pushes and pops per simple call, and native
code mid-call resolves names against it)."* The claim predates the two-phase
call machinery; this phase measured what the stack costs now and what it is
actually for.

## What the measurement found

**The per-call shape has changed.** A simple synchronous call today takes
`prepare_sync_call` (no `EnvScope` at all: the parameter binding runs
unguarded, and the frame env is published in the pending-call slot) and
`enter_pending_sync_call_into`, which pushes **one** entry
(`EnvScope env_scope` on the recycled frame). The conditional pushes are off
the simple path: `special_scope` only when `arguments`/`super`/
`new.target`/a sloppy primitive `this` needs binding, `env_scope` in
`prepare_function_env` only for frames with parameter expressions. Nothing
resolves names against the stack — its only readers are the collector's root
provider (`scope_registry`) and the generator trace that counts a parked
worker's entries. Both halves of the row's parenthetical were stale.

**The cost is inside the host's noise.** The upper bound comes from an
unsound experiment: `EnvScope` reduced to a no-op (no push, no pop — every
scope in the engine unlisted). That mutant is GC-unsafe by construction and
was never committed; it only prices the whole stack:

```
python3 tools/bench/bench_js_core.py build/litebird --baseline build/litebird-main \
    --only call loop recursion property method --reps 31 --no-reference
```

Two batches read `call` **1.03×/1.01×**, `loop` **1.02×/1.04×**,
`recursion` **1.00×/1.01×**, `method` **1.01×**, `property` **1.00×**. So
removing *every* push and pop in the engine is worth at most ~1–3% on the
call-heavy cases and ~0–1% elsewhere; a sound redesign (a cheaper stack, an
intrusive chain through the frames) could keep only a fraction of that, and
a fraction of 1–3% is not claimable against the host's ±20% run-to-run
noise. The row's ② is retired as a cost by measurement, not by a patch.

**The rooting it seems to provide is covered elsewhere.** The suite below
was built expecting the stack to be the thing that keeps a caller's frame
alive while its callee runs — and it passes with the stack fully no-oped.
The reason is in `Heap.cpp`'s collection: the environment snapshot records
every live scope with its own `shared_ptr`, and any scope whose use-count
exceeds the references the collector's own tracing has accounted
(`info.hold.use_count() - 1 != info.seen`) is marked. The `EnvPtr` locals on
the eval recursion's native frames are exactly such unaccounted references,
so a running chain is rooted by arithmetic the stack does not take part in.
The stack's remaining role, per its own comments and its readers, is the
parked-generator accounting: a suspended frame's worker thread keeps its
scopes on its own thread, and the generator cell's trace charges the
`owned_local_ref` entries to the cell so the comparison above stays balanced
— which is why a dropped generator's chain is collected (the suite's block
8) under both the real code and the mutant.

## What changed

No engine code. The contract a future change to any of this machinery must
keep is now pinned by
`tests/suites/1499-a-callers-frame-is-rooted-while-its-callee-runs.cpp`:

1. a caller's frame survives a GC its callee triggers (locals, parameters,
   and a closure over them all answer after the collection);
2. every frame of an 11-deep chain is rooted, each answering after the
   collection below it;
3. 300-deep recursion holds every level through a mid-recursion collection;
4. a native builtin mid-call (a comparator under `sort`) keeps the chain;
5. returned frames pin nothing (the alive count returns to baseline after
   churn);
6. a suspended generator holds its bindings across a `gc()` between
   resumptions;
7. a closure made over a frame the collector has already visited keeps
   working;
8. an unreachable suspended generator leaves nothing behind, measured
   against a control that prices the collector's own measurement artifact
   (each `gc()` result object).

## Verification

- `make -j2 test`: 1287/1287 suites including the new one (cross-origin
  114/114).
- The sanitizer run of the suite passes too (ASan+UBSan), with one
  environmental note for whoever runs it next: at the current suite count
  the unit-suite translation unit no longer fits the sandbox — `cc1plus`
  was OOM-killed compiling it at `-O0 -g0` (the Makefile's
  `SUITES_BINARY_WANTS` note anticipates the limit, written when the same
  compiler held 1.8 GB). Compiling that one unit with GCC's own heap curbed
  (`TEST_OPT="-O0 -g0 --param ggc-min-expand=1 --param ggc-min-heapsize=65536"`,
  used for both the object and the run so the flags match) holds ~1.9 GB
  and finishes; the suite then passes alone under
  `ASAN_OPTIONS=detect_leaks=0` as `asan-suite` runs it. CI's sanitizer job
  runs the ordinary way before the merge.
- The unsound no-op mutant, run against the suite in full: **passed** — the
  recorded reason is the use-count comparison above, not suite weakness;
  the suite pins the *contract* (which both the stack and the comparison
  happen to keep today), not one implementation of it.
- No engine change, so no test262 or bench claim is made beyond the bound
  experiment itself.

## Still open

The task row keeps what this phase did not take: `JsValue::set_property`'s
exotic-branch cost stands as worded; the pool keeps holding frames whose
names only save their re-construction, not their lookup; the bytecode VM
(row 7 of `ROADMAP.md` Wave 2) stays open. The `call` case remains
~14–15× Node on the focused batches, and the scope stack is no longer named
among the reasons.
