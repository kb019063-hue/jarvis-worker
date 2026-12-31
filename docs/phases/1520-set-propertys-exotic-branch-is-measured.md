# Phase 1520: set_property's exotic branch is measured

## What was wrong

`docs/tasks/the-tree-walkers-per-iteration-cost-is-measured-since-phase.md`
listed, third of four after Phase 1499: *"`JsValue::set_property`'s
exotic-branch cost stands as worded — the writes the bench makes go through
the plain paths and no `std::function`-per-write showed in the focused
profiles."* The row suspected the write path's exotic machinery costs every
write even when none of it applies. This phase priced the whole gauntlet,
found the one piece that does, and took it.

## What the measurement found

`set_property`'s head runs, before any store: a canvas-context check, the
primitive-type refusal, the `__proto__` string compare, the exotic `set`
switch, the assign hook, and the wrapped-string index guard. The upper bound
comes from an unsound experiment — the whole gauntlet removed (never
committed; plain stores and the array-length path kept) — against the
pre-change binary, 31-rep focused batches:

- `property` **1.04×/1.05×/1.05×** over three runs; `loop` 0.99–1.05×,
  `call` 1.00–1.02×, `array` 1.01× — the last three inside the host's
  ±20% run-to-run noise, as expected for cases that barely write object
  properties.

So the entire exotic gauntlet is worth ~4–5% of the one case that writes
object properties per iteration, and nothing measurable elsewhere. Removing
only the **canvas check** reproduced the whole bound (`property` 1.04×):
`canvas_context()` pays two out-of-line reads and a guarded function-local
static (`static const std::shared_ptr<...> empty`) per write, on values
that almost never carry a canvas. The string compare, the exotic and
assign-hook branches, and the wrapped-string guard are noise.

## What changed

`src/js/JsValue.cpp`: the canvas block in `set_property`'s head is guarded
by the value's own extra block, checked inline (`if (m_extra)`), with a
comment saying why the answer cannot change — a canvas context lives only
in an extra block, so `canvas_context()` truthy implies `m_extra` non-null,
and both orders answer alike. Functions (whose extra block is their function
payload) still reach the check and fall through it, exactly as before.

The sound guard measures `property` **1.01–1.02×** over four 31-rep runs —
half the bound (the inline null-check itself is the other half), honest
against the same noise floor that made ② unclaimable. It is kept because it
is a two-line short-circuit with no semantic surface, not because the
number clears the house's usual claim bar; the row's ③ is retired by the
measurement either way. The read-side twin (`get_property`'s canvas
fallback) was looked at and deliberately not touched: it runs only on
lookup misses, off every hot path.

## Verification

- `make -j2 test`: 1307/1307 suites including the new one.
- Whole test262 (`built-ins language annexB`, 47,967 tests): **41,493 pass
  on both binaries, 0 diff either way**.
- `tests/suites/1520-a-canvas-write-guard-changes-no-answer.cpp` pins the
  head's contract: offscreen state writes land as own properties with the
  object-a gradient kept as the object that was set; the HTML context
  answers through the prototype accessor and never grows an own
  `fillStyle`; an author's own `lineWidth` shadows the native state from
  then on; a function and a plain object write plainly; wrapped-string
  indices refuse (sloppy silently, strict with a TypeError); `__proto__`
  moves the chain; array `length` shrinks; a primitive's write refuses.

## The mutation ledger

- **killed — the guard never lets the canvas path run** (`if (false)`): the
  engine's own `1043-offscreen-restores-its-paint` fails (`x.fillStyle===g
  && x.strokeStyle===g`), which pins where the head check is load-bearing —
  the paint-object writes of save/restore, not the plain attribute writes
  the prototype accessors already handle. My suite alone does *not* kill
  this mutant, and that fact is recorded rather than hidden: every shape it
  writes routes through the accessors or the exotic, so the head check is
  invisible to it.
- **survived — the guard removed entirely** (the pre-patch code): the
  short-circuit is semantically identical (`canvas_context()` truthy
  requires `m_extra`), so both orders answer alike by construction; the
  bench is its instrument.

## Still open

The task row keeps what this phase did not take: the pool keeps holding
frames whose names only save their re-construction, not their lookup (④),
and the bytecode VM (row 7 of `ROADMAP.md` Wave 2) stays open. The `call`
case remains ~14–15× Node on the focused batches.
