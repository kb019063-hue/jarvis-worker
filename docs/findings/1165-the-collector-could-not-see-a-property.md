# Finding 1165 — The collector could not see a property

- **Phase:** [1165 — A property map's storage counts toward the collector's budget](../phases/1165-a-property-maps-storage-counts-toward-the-budget.md)
- **Task:** [An array's places are not counted by the collector's threshold](../tasks/1051-an-array-s-places-are-not-counted-by-the-collector.md) (row 1051)
- **Suite:** `tests/suites/1165-a-property-maps-storage-counts-toward-the-budget.cpp`
- **Date:** 2026-12-16

## Root cause

The automatic collector arms itself on two counts. One is **cells** —
`new_cell` compares this agent's allocations since its last collection with
`threshold`, which after a collection is `max(8192, surviving_cells)` — and the
other is **bytes**, which only server storage reported: Phase 1091 made an
array's element vector call `account_array_growth`, so a loop making one array
of 100,000 places an iteration is collected instead of growing to three
gigabytes.

A property is neither. `o['k' + i] = i` makes a `PropertyMap::Entry` — a
`std::string` key, a `JsValue` value, an optional setter and a flags byte, some
sixty bytes — and the string a `PropertyMap` keeps its hash index in. The
object itself is one cell, and stays one cell however many properties it takes.
So a program whose garbage is property maps told the collector one thing per
object and nothing at all about the hundreds of kilobytes behind it:

```js
var o = {}, c0 = gc().collections_count;
for (var i = 0; i < 300000; i++) o['k' + i] = i;
// main: collections 1 -> 2     this head: 1 -> 4
```

and a loop that makes a fresh map each time (20,000 objects of 64 properties)
held **93.5 MB** of peak resident memory on `main`, against a sixteen-megabyte
budget the collector believed it was keeping to.

## The fix

`PropertyMap::entry` — the one place a key enters a map, as its own comment in
Phase 1078 says — reports what the entry costs:

```cpp
heap_account_spill(sizeof(Entry) + key.size());
```

`heap_account_spill` is the same byte budget an array's places pay into, by the
calling thread's agent, because a `PropertyMap` does not know which object owns
it and an object is written where no heap is at hand. `Heap::account_spill` is
`account_array_growth`'s body, and `account_array_growth` is now a call to it,
so there is one budget and one arming path.

**The batch is the whole of the engineering.** A property enters a map millions
of times in a run, so an account per entry means a lock per entry: taking the
heap's mutex for every one cost **12 %** of a loop making 300,000 small objects.
One flush per kilobyte still cost 8 %. The count is kept in a thread-local and
handed over eight kilobytes at a time — a thousandth of the budget, finer than
any moment a collection can be served at — and the loop is back within noise.

What a frame's own thread does with it: `t_agent` is 0 there, so a generator or
an `async` function accounts as the page it belongs to, which is the budget its
garbage is charged to anyway.

## Bite proof

The suite's first two lines are the bite, and they are counts the engine gives
script (`gc().collections_count`), not timings:

| | control (a loop that allocates nothing) | the same loop, a property each time |
| :--- | :--- | :--- |
| `main` at `97d3ec4` | 1 | **1** |
| this head | 1 | **3** |

300,000 entries of about sixty bytes is eighteen megabytes against a
sixteen-megabyte budget, so the map alone asks for two collections more than a
loop that allocates nothing; on `main` it asks for none. The other nine lines of
the suite are the answers that must not move, and they are Node v22.22.3's and
Chromium 158's line for line: the integer-first key order, `defineProperty`'s
hidden property, a getter counted per read, `delete`, the `for`-`in` walk, a
spread, `JSON.stringify`, and twenty keys summed.

Peak resident memory, `/proc/<pid>/status`'s `VmHWM`, two runs each, one build
directory, the same page:

| the page | `main` `97d3ec4` | this head |
| :--- | :--- | :--- |
| 20,000 objects of 64 properties, thrown away (`maps`) | 93.4–93.8 MB, 1208–1231 ms | **43.6–44.0 MB, 1038–1129 ms** |
| 300,000 small objects with three properties (`bench`) | 375–408 ms | 377–449 ms (within noise) |

`make test` passes all 1,043 suites, the cross-origin suite's 114 checks pass,
`make js-conformance` is 1,154/1,158 before and after, and this suite alone
passes under ASan and UBSan.

## What is still open

The row named four kinds of storage and this phase takes one. **Strings** do
not starve the way an array does — 20,000 strings of 100,000 characters, thrown
away, peak at 13.1 MB on both builds, because each buffer is freed the moment
the next is made — so a string budget would buy nothing a program can see
without also paying for it; it stays open as part of the row, to be measured
where it does (a page that retains them). **Hole bitmaps** and a **deque's
overhead** are small next to an element vector and stay open. And the budget is
still an estimate, not a cap: a collection waits for a safe point, and `gc()`
is unchanged.
