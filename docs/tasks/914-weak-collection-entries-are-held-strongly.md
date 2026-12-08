# Weak collection entries are held strongly

A `WeakMap` or `WeakSet` entry whose key is otherwise unreachable is specified
to disappear: the entry is removed, and the key and value are collected. Here
`CollectionData` traces its keys and values like any other reference, so every
entry lives as long as the container. Semantically invisible — a weak
collection cannot be iterated or sized, and there is no `FinalizationRegistry`
to observe from — but a real memory-behavior gap: a cache keyed by a `WeakMap`
is a leak.

Measured 7 December 2026 by Phase 914, `main` at `08cf868` with that phase's
build (identical before and after: the phase changed key validity, not
tracing). Two thousand key/value pairs referenced only by a `WeakMap`, then
`gc()` twice:

```
base=590 held=4591 freed=590 control=590
```

`held` is the map keeping all 4,000 objects plus its own entry cells alive;
dropping the map itself (`freed`) returns to the 590 baseline, as does the
control loop that never stores the pairs. The script:

```
function cells() { gc(); gc(); return gc().alive_cells; }
var base = cells();
var wm = new WeakMap();
(function () { for (var i = 0; i < 2000; i++) { var k = { i: i }; wm.set(k, { j: i }); } })();
var held = cells();
wm = null;
var freed = cells();
(function () { for (var i = 0; i < 2000; i++) { var k = { i: i }; k.dead = { j: i }; } })();
var control = cells();
console.log('base=' + base + ' held=' + held + ' freed=' + freed + ' control=' + control);
```

**Still open:** entries are traced strongly, so unreachable keys are never
collected while the container lives. The fix is ephemeron tracing in the
collector: trace `CollectionData` entries only when their key is otherwise
reached, and drop the entry when it is not. Suite 914's GC block pins the
current behavior from the other side (entries reachable through a live key
survive collection), so it must keep passing while `held` above falls to the
baseline.

## Files

`src/js/BuiltinsCollections.cpp` (`CollectionData` storage and tracing),
`src/js/Heap.cpp` (what ephemeron tracing would hook into), a suite of its
own.

## Described in

ECMA-262 `WeakMap` / `WeakSet` (entries with unreachable keys are removed);
[Phase 914](docs/phases/914-weak-collection-constructors-and-upsert.md),
[finding 914](docs/findings/914-weak-collections-skipped-their-own-protocol.md).

## Note

Measure residue at two sizes with the map kept and the keys dropped, never at
the bottom of the filling loop. Touches the collector's tracing of one
container: not beside a row that changes `src/js/Heap.cpp`.
