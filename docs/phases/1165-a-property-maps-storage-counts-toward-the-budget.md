# Phase 1165 — A property map's storage counts toward the collector's budget

- **Finding:** [1165 — The collector could not see a property](../findings/1165-the-collector-could-not-see-a-property.md)
- **Task:** [An array's places are not counted by the collector's threshold](../tasks/1051-an-array-s-places-are-not-counted-by-the-collector.md) (row 1051)
- **Suite:** `tests/suites/1165-a-property-maps-storage-counts-toward-the-budget.cpp`
- **Pull request:** `#1165`
- **Date:** 2026-12-16

## What the row asked

Row 1051 filed what Phase 1051 measured: the automatic collector arms itself on
cells and, since Phase 1091, on the bytes an array's element vector reports — so
a loop making one array of 100,000 places an iteration is collected instead of
growing to three gigabytes. The row's "Still open" names what was left:
**"property maps, strings, hole bitmaps, deque overhead and other variable-sized
storage do not contribute."** This phase takes the first of them.

## What changed

1. **`PropertyMap::entry` reports its entry** (`src/js/JsValue.cpp`): on the one
   insert path a key takes into a map, `heap_account_spill(sizeof(Entry) +
   key.size())`. That covers every door a property comes in by — a write, a
   literal, `defineProperty`, a class field, an interface's members — because
   they all end in that call.
2. **`heap_account_spill`** (`src/js/Heap.cpp`, declared in `Heap.hpp`): the
   account goes to the calling thread's agent. A map does not know which object
   owns it, and an entry is written where no heap is at hand, so this is the one
   door into the budget that does not need a pointer. A frame's own thread has
   no agent and accounts as the page's, which is the budget its garbage is
   charged to anyway.
3. **One budget, not two**: `Heap::account_array_growth` is now
   `Heap::account_spill`, and the array path is a call to it, so an array's
   places and a map's entries arm the same pending flag under the same mutex.
4. **Eight kilobytes at a time**: a property enters a map millions of times in
   a run, so a lock per entry is felt. Per entry cost 12 % of a loop of small
   objects; per kilobyte cost 8 %; the count is kept in a thread-local and
   handed over once eight kilobytes have piled up, which is within noise and a
   thousandth of the sixteen-megabyte budget.

Nothing else moves: a collection is still only *requested* here and served at a
safe point, `gc()` is unchanged, and the answers the map gives are unchanged.

## Bite proof

The suite's first two lines are counts the engine gives script, so the bite is a
number and not a timing: a loop that allocates nothing provokes one collection
on both builds; the same loop adding a property each time provokes one on both
— **on `main` at `97d3ec4` that is 1 against 1, and with this change 3 against
1**, because 300,000 entries of about sixty bytes is eighteen megabytes against
a sixteen-megabyte budget.

Peak resident memory (`VmHWM` of the process, two runs each, one build
directory):

| the page | `main` | this head |
| :--- | :--- | :--- |
| 20,000 objects of 64 properties, thrown away | 93.4–93.8 MB, 1208–1231 ms | **43.6–44.0 MB, 1038–1129 ms** |
| 300,000 small objects of three properties | 375–408 ms | 377–449 ms (within noise) |

```text
make test                      all 1043 engine test suites passed; cross-origin suite 114 checks, 0 failures
make suite (this one)          passed
make -j2 asan-suite (this one) passed (ASan + UBSan)
make js-conformance            1,154/1,158 before and after
```

## What is still open

The row stays open and this phase is written into it. **Strings** were measured
first and do not starve: 20,000 strings of 100,000 characters thrown away peak
at 13.1 MB on both builds, because each buffer is freed as the next is made, so
a string budget buys nothing visible until a page *retains* them, and that wants
its own measurement. **Hole bitmaps** and a **deque's** overhead are small next
to an element vector. The budget stays an estimate, not a cap, and a collection
still waits for a safe point.

## Files

`src/js/JsValue.cpp` (`PropertyMap::entry`), `src/js/Heap.cpp` and
`include/litebird/js/Heap.hpp` (`account_spill`, `heap_account_spill`),
`tests/suites/1165-a-property-maps-storage-counts-toward-the-budget.cpp`,
`docs/tasks/1051-an-array-s-places-are-not-counted-by-the-collector.md`
