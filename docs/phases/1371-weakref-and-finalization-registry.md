# Phase 1371: WeakRef and FinalizationRegistry

[Task: a built-in constructor refuses a call since Phase 396](../tasks/a-built-in-constructor-refuses-a-call-since-phase-396.md)
(its open `WeakRef` and `FinalizationRegistry`);
[finding 1371](../findings/1371-a-weak-key-without-a-cell-looked-dead.md).

## What changed

- `src/js/BuiltinsWeakRef.cpp` (new): both classes, ECMA-262 §26.1 and §26.2,
  with `requires 'new'` and Node v22.22.3's words for the refusals. Installed by
  `install_collection_builtins`.
- `include/litebird/js/WeakStore.hpp` (new): the owner of a weak entry is now a
  `WeakStore` with a virtual `drop`, where the collector's hook used to cast it
  to a `Map`'s data. `WeakMap`, `WeakSet`, `WeakRef` and one registration of a
  registry are the four owners.
- `src/js/Heap.cpp`: the two faults of finding 1371. The settled weak entries
  are also let go after the lock is, since one can be the last owner of a
  function whose captures have destructors.
- `EventLoop::keep_during_job`: §9.11's kept objects. Making a `WeakRef` and
  reading one keep the target until the job and its microtasks are over, so two
  reads in one job agree. The list goes at the end of a microtask checkpoint
  with no script on the stack; a loop belongs to one agent, so a worker has its
  own.
- A cleanup is one task however many targets died. It is posted from inside the
  collection, which allocates no cell and runs no script. A callback that throws
  is reported, and the cells after it get another task.
- `JsOps.*`, `BuiltinsObject.cpp`, `Heap.hpp`: the two prototypes, their roots,
  the two object kinds, and `structuredClone` refusing both.

## Verification

Measured 23 December 2026, before = `2fcd5e95f`.

- The whole of test262 (`built-ins language annexB`, 47,967 run): 40,870 → **40,952**,
  82 gained and 0 lost. `built-ins/WeakRef`, `FinalizationRegistry`, `WeakMap` and
  `WeakSet`: 226 → **302 / 302**.
- Two probes run in Node v22.22.3 and here: 47 answers about the interfaces, of
  which only the receiver words below, `Proxy` and the name in "is not a
  constructor" differ; 19 about lifetimes (20,000 targets among them), all equal.
- `make test`: 1,203 suites. Suite 1371 also covers a worker.
- `make verify-gc-stress`: 0 cases differ. `make gc-oracle`: pass.
- js-conformance 1,201 / 1,203, dom 678 / 678, url 1,188 / 1,188, xml
  1,718 / 1,718, tree construction 1,973 / 1,973, WPT 10,128 / 10,384 as listed.
  `make diff-trees`: 0 differ.
- Ten `gc()` calls over 200,000 kept objects:
  3.20, 3.45, 3.44 s before and 3.31, 3.35, 3.76 s after, which is the machine's noise.
- Not finished here: suite 1371 in the sanitizer build (28 files compiled in half
  an hour; stopped). CI runs it.
- Not run here: `make diff-xml` (the sandbox's Python has an expat it refuses) and
  `make fuzz` (needs the sanitizer build). CI has both.

## Still open

- `SharedArrayBuffer` does not exist (the same task).
- A symbol target is never collected: the collector counts every symbol as
  reachable (Phase 931), so its `WeakRef` never empties and its registration
  never calls back. The standard allows it.
- A registry that is itself unreachable calls nothing back. The standard allows
  that too, and Node does the same.
- The receiver in "called on incompatible receiver" is `[object Object]`, as for
  this engine's `Map`; Node says `#<Object>`.
