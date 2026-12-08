# The weak collection that was not weak

**Finding 931.** A `WeakMap` held its entries the way a `Map` holds its own. The
storage is shared — `CollectionData`, and one `make_collection` for all four
classes — and the trace installed beside it marked every key and every value
unconditionally. The one behaviour that distinguishes a weak collection from a
strong one was therefore absent: an entry's value stayed reachable as long as
the container did, no matter what happened to the key.

```cpp
// before: the same trace for Map, Set, WeakMap and WeakSet
for (const auto& entry : d->entries) {
    heap.mark_value(entry.key);
    heap.mark_value(entry.value);   // a WeakMap's value, marked like a Map's
}
```

**Measured, before any change.** The task file's script fills a `WeakMap` with
2,000 pairs from a loop whose block has ended, then collects:

```
base=590 held=4591 freed=590 control=590
```

4,001 cells — two per entry plus the map — standing after three `gc()` calls.
The mapless control returns to 590, and so does dropping the map. At the bottom
of the filling loop the same map reads low and looks innocent, which is why the
task file insists on measuring with the map kept and the keys dropped.

**Why nobody saw it.** A `WeakMap` cannot be iterated and has no `size`, so no
program could enumerate the entries that should have died, and no program could
name a dead key to ask `has` about it. `get` on a key the script no longer holds
returns `undefined` either way. The defect is invisible to semantics and only
visible in `alive_cells` — which makes it exactly the kind of thing the task
board exists to keep from being forgotten.

**The fix has three parts, and the middle one is the trap.** The trace reports
`(key, value, owner)` to the collector instead of marking the value; the
collector replays the queue after the mark settles, marking a value only once
its key is marked, and drops the entry when it never is. The trap is the counting
pass. `JsValue` holds its cell through a counted `CellRef`, so the handle in the
entry table is a genuine owner, and a trace that skips `mark_value` in the
counting pass leaves the cell's `handle_count` above the count of references
found inside the heap. `collect` reads that difference as "something outside
holds this" and makes the cell a **root** — every key marked before the drain,
every entry live, the measurement unmoved at 4,591. The count must be taken;
only the mark is withheld. (The first build here did exactly this and printed
`held=4591` with 2,000 queued ephemerons, all 2,000 keys marked.)

**A symbol is not a cell, and its entry must not be dropped.** A symbol's
identity is its shared extra block; the collector marks nothing for one, so
"unmarked" would be the answer for every symbol key ever stored. Suite 914's GC
block — written by the previous phase for the opposite purpose — caught it in
one run: a registered symbol in a `WeakMap`, read back after a collection,
answered `undefined`. `is_marked_reachable` now answers `true` for a symbol,
which is the honest answer: nothing can mark one, so asking whether it is
reachable is asking whether it exists.

**Measured, after.** `base=590 held=591 freed=590 control=590` — the map and
nothing else. At two sizes, as the task file requires: 1,000 entries leave 3
cells over the base, 2,000 leave 3, and the base comes back when the maps go.
The new suite is red on the build before the change (`leaked:4001`) and green
after, with all 890 suites passing.

**The rule it leaves.** *A weak collection's trace may report an entry, but it
may not walk to it: whether the key survives is the question the collector is
there to answer, and a trace that asserts the answer has stopped being a garbage
collector for that entry. And a cell that some table still holds a counted
handle to is a cell the collector must still count — withhold the mark, never
the count.*
