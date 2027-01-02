# Finding 1708 — every call level was a native activation

A `return` in tail position — `return f(n - 1)`, `return o.f(n - 1)`, `return f\`${n - 1}\`` — was
evaluated through the ordinary call paths, the same ones an argument expression takes. Each level
of a tail-recursive chain therefore paid a full native activation (208 bytes after Phase 901), and
`f(1,000,000)` died at the 20,000-level cap with `RangeError: Maximum call stack size exceeded`,
where ECMA-262 §10.2.3 (through §14.6.2's tail positions) requires the running frame to be reused:
on Node v22.22.3 the same chain completes.

The machinery to reuse the frame already existed — Phase 901's pending-sync-call slot stages a
call's node, environment, receiver and arguments for the fast paths to rebind — but nothing wrote
a tail call into it from a `return`: the slot was consumed only by the calls the fast paths had
staged themselves. The unwinding loop did not exist; the return's call re-entered the interpreter
below the caller's frame no matter what shape it had.

Two behaviours on the way make the defect visible without the depth probe:

- A `return f()` inside a `try` with a `catch` kept its ordinary nesting before this phase, so a
  throw from `f` stayed catchable. The first cut of the fix trampolined that call and the throw
  escaped the handler (§14.16 keeps the try Block out of tail position for exactly this); the
  final code reads the tail positions §14.16 actually grants.
- An overflow pinned through a tail-recursive chain (`function inf(n) { return inf(n + 1); }`)
  stopped overflowing — suites 836 and 1206 pinned the bounds of the ordinary evaluation through
  such a chain and had to re-pin it through an ordinary one.

The fix is Phase 1708: `exec_tail_return_stmt` stages the tail call into the slot and answers
`Flow::TailCall`; `drive_trampoline` rebinds and runs while the body keeps recording tails.
