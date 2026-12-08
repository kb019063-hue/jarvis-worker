# A weak entry is an ephemeron, not a reference

**Phase 931, finding 931, task row 84.** `CollectionData` traced every entry it
held the way a `Map`'s entries are traced: key and value, both unconditional.
A `WeakMap` and a `WeakSet` share that storage and that trace, so an entry's
value was reachable exactly as long as the container was, whether or not the
script could still name the key. 2,000 pairs written from a loop whose block
had ended held `alive_cells` at 4,591 against a 590 baseline — 4,001 cells,
two per entry plus the map — and stayed there for as many `gc()` calls as the
script cared to make. The control loop that stores the same pairs in a plain
object and drops them returned to 590; so did dropping the map itself.

Nothing a script can observe *semantically* was wrong: a `WeakMap` has no
`size` and cannot be iterated, so no program could see those entries. A `get`
on a dead key correctly answered `undefined` even before this phase, because no
script could name the key to ask about. What was wrong is the memory behaviour
that is the entire point of a weak collection, and it is measurable — which is
why the task file already carried the script.

## What changed

**1. The trace asks instead of asserting.** `make_collection` already installs
one `trace_extra` for all four classes; it now reads `klass`, computed where the
collection is made rather than inside the trace:

```cpp
const bool is_weak = klass == ObjectClass::WeakMap || klass == ObjectClass::WeakSet;
const bool key_only = klass == ObjectClass::WeakSet;
```

A `Map` or `Set` keeps the old trace: key and value, both marked, unconditionally.
A weak collection marks neither during the mark pass. It reports the pair to the
collector instead — `heap.mark_ephemeron(entry.key, entry.value, d.get())` — and a
`WeakSet` reports its member as both key and value, because a member is the value
of nothing.

**2. The counting pass still counts.** This is the part that is easy to get
wrong, and it took a rebuild to find: `JsValue`'s cell handle is a counted
`CellRef`, so the handle in the entry table is a real owner. When the entry trace
skipped `mark_value` entirely for a weak entry, the counting pass never counted
that handle, the cell's `handle_count` stayed above `gc_seen`, and step 2 of
`collect` promoted it to a **root** (`handle_count != gc_seen` means "something
outside the heap holds this"). Every key was then marked before the drain ever
ran, all 2,000 entries looked live, and the number did not move by one cell. The
trace now counts in both cases and only the *mark* is withheld:

```cpp
if (heap.counting()) { heap.mark_value(entry.key); heap.mark_value(entry.value); }
else if (key_only)   { heap.mark_ephemeron(entry.key, entry.key, d.get()); }
else                 { heap.mark_ephemeron(entry.key, entry.value, d.get()); }
```

**3. The collector drains the queue to a fixed point.** `Heap::collect` gained a
step 3b between the mark and the sweep. Each pass walks the queued entries, marks
the value of every entry whose key is already marked, and then finishes the
ordinary gray drain — `drain_gray()`, the same loop step 3 runs, lifted out of it
— because a value that survives may reach a cell whose own trace reports another
entry. A pass that marks nothing new ends the loop. Progress is measured by
`mark_value_reporting`, which asks the cell whether it was already marked before
marking it: `mark_value` is idempotent, so "my key is reachable" is not progress
and looping on it does not terminate. (A first version did exactly that and hung.)

**4. A dead key takes its entry with it.** After the drain, every entry whose key
was not reached is dropped. The collector does not know what a `CollectionData`
is — it is local to `BuiltinsCollections.cpp` — so this goes through a registered
hook, `Heap::set_weak_entry_dropper`, in the shape of the existing
`EnvironmentTracer`: the collections code installs one function that calls
`CollectionData::remove`, which already clears the key and value and decrements
`live`. Putting it there rather than reimplementing the index fix-up is what
keeps the lookups honest — the entry is gone, so `has` says `false` and `get`
says `undefined` for a key that somehow reappears with the same identity.

**5. A symbol key is never dropped.** A symbol is not a cell: its identity is the
shared extra block behind `CellRef`, and nothing in the collector marks one.
Suite 914's GC block caught this immediately — it keeps a *registered-or-not*
symbol in a `WeakMap` and reads it back after a collection, and the first build
here dropped that entry. `is_marked_reachable` answers `true` for a symbol: no
mark can exist for one, so "is it reachable" is "does it exist", which it does
for as long as any table can name it.

## Verification

- **The task's own measurement**, `build/litebird --run-js "$(cat /tmp/leak.js)"`,
  before this phase: `base=590 held=4591 freed=590 control=590`. After:
  **`base=590 held=591 freed=590 control=590`**. `held` is the map alone — the
  one cell a live container is — and `freed`/`control` are unchanged.
- **Two sizes, as the task file demands** (residue at two sizes, map kept, keys
  dropped, never at the bottom of the filling loop): 1,000 entries leave 3 cells
  over the base and 2,000 leave 3 — `base=592 s1000=593 s2000=593 after=592`,
  and `after` is the base again once both maps are dropped. The residue does not
  grow with the number of dead entries, which is the property a leak breaks and
  a fixed offset from some other cause would not.
- **Node-visible behaviour is unchanged**: a live key still reads back after five
  collections, a dead key's `has` answers `false` and `get` `undefined`, a
  `WeakSet` member behaves the same way, and an unregistered `Symbol()` key keeps
  its entry.
- **Unit suites:** new `tests/suites/931-weak-collection-entries-are-ephemerons.cpp`
  (nine blocks: the measurement at 2,000, flat residue at two sizes, a live key
  carrying its value across five collections, a dead key gone from `has` and
  `get`, a later write not reviving a dead entry, a `WeakSet` member, an
  unregistered symbol key, and dropping the map freeing everything).
  It is **red on the build before this phase** — `got: leaked:4001`, exactly
  4,591 − 590 — and green after. `make -j2 test` passes every suite (896 on the
  tree this landed against; the count moves with `main`), suite 914's GC block
  among them, and 114/114 cross-origin checks.
  `make -j2 asan-suite SUITE=tests/suites/931-...`: passes alone, no ASan or
  UBSan findings.

## Still open

- **A primitive key's entry.** `WeakMap.prototype.set` refuses a primitive key,
  so the path is unreachable from a script; `is_marked_reachable` answers `false`
  for one and the entry would be dropped, which is the right answer for a table
  that somehow held one.
- **The queue is per collection and not per agent.** `m_ephemerons` is filled by
  a trace and drained by the same `collect` call; an entry reported by another
  agent's cell is dropped like any other, which is what step 2 already does with
  another agent's cells (it marks them and never looks inside).
- **`alive_cells` still counts a retained-but-empty cell.** The sweep frees a
  garbage cell only when its `handle_count` reaches zero, so the residue figures
  above include any cell some handle elsewhere has not yet released. That was
  true before this phase and is not changed by it.
