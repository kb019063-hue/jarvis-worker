# Finding 1499: the use counts root what the stack lists

## The mechanism

The collector cannot scan native stacks, so running code needs its scopes
rooted some other way. Phase 1499 set out to price the mechanism the task
row named — the per-thread scope stack that `EnvScope` maintains — and
found it is not the mechanism that does the rooting.

The actual rooter is arithmetic in `Heap::collect_garbage`: the environment
snapshot (`JsEnvironment::snapshot`) registers every live scope with a
`shared_ptr` of its own, and every scope whose use-count is higher than the
references the collector's own tracing has accounted is marked:

```cpp
for (const auto& [scope, info] : m_scopes) {
    // One owner is the snapshot's own.
    if (info.hold.use_count() - 1 != info.seen) mark_environment(scope);
}
```

The `EnvPtr` locals on the eval recursion's native frames hold use-counts
nothing accounts, so a caller's frame is marked while its callee runs —
without the scope stack listing it. The proof is empirical: the phase's
suite (caller chain, deep chain, 300-deep recursion, a comparator under
`sort`, returned-frame churn, generator parking and dropping) passes with
`EnvScope` no-oped entirely.

That comparison is deliberately blunt: *anything* unaccounted keeps its
scope alive, which is safe for running code and wrong for a suspended
generator — a parked frame's worker thread keeps real references on its own
native stack, and if those were left unaccounted, an unreachable generator
would root its whole enclosing chain forever. That is the scope stack's
remaining job: a suspended generator's trace charges the `owned_local_ref`
entries of its worker's stack to the generator cell
(`heap.count_environment(entry.env, 1)`), balancing the comparison so the
chain dies with the cell — and the registry provider skips stacks whose
owner frame is neither running nor a coroutine, so the generator's own trace
is the only voice for them. The suite's block 8 (a dropped suspended
generator measured against a control) pins the observable end of that
balance.

## What a suite can and cannot see

The phase's suite pins the **contract**, not an implementation: a running
chain is rooted, a returned one is not, a parked one dies with its cell.
Both of today's mechanisms (the scope stack and the use-count comparison)
keep it, so the unsound no-op mutant passes — that survivorship is the
finding, recorded here with its reason rather than hidden. The suite earns
its keep the day either mechanism changes: a smarter snapshot accounting
that stops comparing use-counts, or a redesign of the scope stack, must
still answer all eight blocks, and a UAF-class or leak-class mistake in
either shows up there first.

## Why the cost retired

With the rooting covered by comparison, the stack is pure bookkeeping: one
push and pop per simple call, two more at most on the conditional paths,
read by nothing but the collector and the generator trace. Priced by an
unsound no-op against the pre-change binary, the whole of it is worth
1.00–1.04× across the bench's cases — inside the host's noise, and
therefore not claimable by any sound optimization of it. The task row's ②
is retired as a cost; the row keeps ③, ④ and the bytecode VM.

## Files

`src/js/JsEval.cpp` (unlisted-by-experiment only; unchanged in this phase),
`src/js/Heap.cpp` (read; unchanged), `tests/suites/1499-a-callers-frame-is-rooted-while-its-callee-runs.cpp`
