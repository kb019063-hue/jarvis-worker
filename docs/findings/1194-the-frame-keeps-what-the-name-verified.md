# Finding 1194: the frame keeps what the name verified

## The mechanism

Phase 836's pool already answered *where* a call frame comes from; this phase
answers *what is in it*. A released frame used to be an empty shell with
reserved capacity: `clear_for_pool` dropped the `Binding` vector wholesale,
names included, and the next call reconstructed every binding through
`define_fresh` — an SSO string copy and a flag-ful struct write per slot, a
`has_own` walk per `var`, all of it per call, none of it allocating.

The rebuild is replaceable because the binder *re-verifies everything it
writes*. `FrameBinder::put` looks for the name it is about to write among the
slots written so far; it overwrites the one it finds, or renames and fills
the next, resetting `is_const`/`is_lexical`/`is_initialized` to what a fresh
binding gets. `frame_done` then normalises the frame to exactly what the
call wrote — bindings a body appended (a sloppy direct `eval`'s `var`, which
is `is_deletable` and lives past the frame's slots) are erased, and a frame
that lost a slot is refused outright. After those two steps a reused frame
and a freshly built one are the same object state; the owner check in
`frame_reusable` only picks which of the two writers (`binder` vs
`define_fresh`) does the work. That is why dropping the owner check as a
mutation changes nothing observable — and why the design is safe against
every stale-frame hazard the pool could hand out:

- **another function's frame** — the gate refuses it; even if it did not,
  the binder renames every slot it writes and `frame_done` erases the rest;
- **a stale owner** (the AST of an unloaded script, a collected
  `new Function` whose address a new node reused) — same answer: the names
  written are the calling node's own, re-checked per put;
- **an `eval` that added a binding, or a `delete` that removed one** — the
  shape no longer matches, so the gate rebuilds; and if the gate were
  wrong, `frame_done` erases or refuses;
- **a frame that escaped as a closure** — never pooled at all
  (`use_count() > 1` at release, Phase 836's gate), so 150 closures each
  keep their own `a`.

The one mutation that bit — keeping the *values* in pooled frames — was not
a semantic difference at all but a GC one: pinned cells in the pool. It
showed as +2 alive cells after churn (section 20 of the suite), and the
value reset stays for that reason. Note the asymmetry: names in a pooled
frame are dead data (the binder rewrites them before any lookup can run),
but values in a pooled frame are live references the collector can see.

## The stack side

`stack_floor()` recomputed `top - (limit - offset)` per check from state
that is fixed the moment the thread's probe answers. The cache keyed on the
bounds snapshots is exact, not approximate — the arithmetic is a pure
function of the two numbers. What the cache does *not* remove is the frame
probe itself: `__builtin_frame_address(0)` per check. Reading it inline in
`stack_is_exhausted` (inlined into the walker) instead of through the
`noinline` wrapper removes a call+ret per checked level; the wrapper's
`noinline` exists so a folded probe does not measure *some other* frame, but
the frame the walker is in is precisely the one the next level is added to,
so reading it in place is the more honest measurement, not a sloppier one.
The depth probes (186,539 → 186,541 counted levels) confirm the margin did
not move: `kStackReserveBytes` is 1 MB and the check runs at every frame
entry, so one frame's worth of slack in *where* the address is read from is
noise.

The `eval_into` loop check moved from per-`continue`-pass to per-call for
the same reason: the loop's `continue` arms (Conditional, Sequence) reuse
one native frame, and every expression they hand to a nested `evaluate`
lands in a fresh `eval_into` that checks at its own entry. The mutation that
disables the check outright is killed by the deep-expression-nesting section
of the suite — 60,000 nested `[` parse and evaluate without any
`CallDepthGuard` between the walker frames, so the probe is the only thing
standing between that source and the native stack.

## Numbers, honestly

Four interleaved 31-rep `call` batches read `1.06×, 1.08×, 1.09×, 1.08×`;
two full 11-rep seven-case runs read `call` `1.08×/1.07×`, `recursion`
`1.09×/1.10×`, `method` `1.01×/1.02×`, and the non-call cases
`0.95×–1.01×` — the same spread the same-binary self-noise run produces
(`0.97×–1.01×`). So: the call case sits a consistent few percent above the
noise floor, recursion the same, method at the edge, the rest unchanged.
The absolute call cost moved from ~450–490 ns to ~420–460 ns; the row's
"~22–24× Node" is now ~14–15× on the focused batches, mostly because Node's
own numbers moved on the quieter host. The remaining gap is the row's
"slot-indexed bindings or the bytecode VM", untouched here.

## Where the phase deliberately stopped

- `lookup()`/`find_own` still walk names linearly per access. A slot-indexed
  frame (binding slot numbers resolved once per node, cached on it) is the
  next step and is a different order of change: it turns every identifier
  read into an indexed load but has to stay correct across `eval`,
  `delete`, `with` masking and the hash-index threshold.
- `EnvScope` still pushes and pops the thread's active-scope stack twice per
  simple call. The stack is what native code running mid-call resolves
  names against; taking a call off it changes what `eval` and accessors see.
- The `set_property` exotic-branch wording in the row could not be tied to
  a per-write `std::function` in the paths the bench exercises (plain data
  property stores never reach the exotic branch, and Phase 425 already
  fast-pathed the global writes); the row keeps the item open.
