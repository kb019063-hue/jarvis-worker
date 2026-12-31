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

**Done in Phase 931** ([phase](docs/phases/931-weak-entries-are-ephemerons.md),
[finding](docs/findings/931-a-weak-trace-asserted-what-the-collector-asks.md)).
A weak collection's trace now reports each `(key, value)` pair to the collector
instead of marking the value, and `Heap::collect` replays that queue to a fixed
point after the mark: a value is marked only once its key has been reached some
other way, and an entry whose key is never reached is dropped from its
`CollectionData`. The measurement above reads **`base=590 held=591 freed=590
control=590`** — the map alone — and two sizes (1,000 and 2,000 entries) leave
the same 3 cells, so residue does not grow with the number of dead entries.
Suite 914's GC block keeps passing: a live key carries its value across five
collections, and a symbol key's entry is never dropped, because a symbol is not
a cell any mark can reach. New: `tests/suites/931-weak-collection-entries-are-ephemerons.cpp`,
red on the build before the phase (`leaked:4001`) and green after.

## Files

`src/js/BuiltinsCollections.cpp` (`CollectionData` storage, the per-class trace
and the weak-entry dropper), `src/js/Heap.cpp` (`mark_ephemeron`, the post-mark
drain, `is_marked_reachable`), `include/litebird/js/Heap.hpp` (`Ephemeron`,
`WeakEntryDropper`), and `tests/suites/931-weak-collection-entries-are-ephemerons.cpp`.

## Described in

ECMA-262 `WeakMap` / `WeakSet` (entries with unreachable keys are removed);
[Phase 914](docs/phases/914-weak-collection-constructors-and-upsert.md),
[finding 914](docs/findings/914-weak-collections-skipped-their-own-protocol.md);
[Phase 931](docs/phases/931-weak-entries-are-ephemerons.md),
[finding 931](docs/findings/931-a-weak-trace-asserted-what-the-collector-asks.md).

## Note

Measure residue at two sizes with the map kept and the keys dropped, never at
the bottom of the filling loop. Touches the collector's tracing of one
container: not beside a row that changes `src/js/Heap.cpp`.
