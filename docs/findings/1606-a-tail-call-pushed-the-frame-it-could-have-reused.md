# A tail call pushed the frame it could have reused

**Finding 1606** — the interpreter already had the shape a tail call needs; what
was missing was two opcodes and one epilogue.

## What I expected

That tail calls would be the hard proposal: a call that does not grow the stack
sounds like a change to the calling convention, and the interpreter is a
computed-goto loop with frames in an array.

## What it was

The array *is* the answer. `op_Call` computes `fp = sp - params` and jumps to
`enter`, which writes `frames[here.depth++]`. A tail call is the same jump with
the arguments moved down to `fp` and `depth` decremented first, so `enter`
overwrites the slot it just freed: `--here.depth; goto enter;`. Nothing else in
the interpreter changed, and 100,000 calls deep is constant stack because the
depth never grew past two.

Three things were less obvious than the jump:

**The callee's results must equal the function's, as types.** The proposal is
explicit and V8 enforces it: a `return_call` to a function returning `i64` from
one returning `i32` is a validation error, not a truncation. The engine's
`Code::results` is a *count*, so the check has to compare the `FuncType`'s
result vector with the enclosing function's — the count would have let the
wrong module through.

**A tail call into a host function is not a tail call into `enter`.** JS
functions have no `Code` to enter: `call_host` runs them and writes their
results where the arguments were. So that path calls the host and then does what
`return` does — which meant factoring `op_Return`'s epilogue into a label both
can jump to, rather than copying it. Without the factoring the JS-import row
answers with a stale frame's value.

**The measurement needs a control.** "Deep recursion works now" is not evidence
of a tail call; a bigger stack would answer the same. The suite therefore holds
both: `return_call` 100,000 deep answers, and the *same module written with
`call`* overflows at the same depth. Node agrees on both, which is what makes
the pair a measurement rather than a claim.

## What the probes were worth

- The proposal's own 108 commands pass in the engine on the first run after the
  change, and Node passes all 108 too — the two agree on every command,
  including the validation refusals.
- The three refusals the suite holds differ from V8's in *words* only: V8 says
  `return_call: tail call type error @+34` and `not enough arguments on the
  stack for return_call (need 1, got 0)`; this engine says what the rule was and
  where. The class (`CompileError`) and the byte offset agree. That is the same
  shape of difference #1513 found in `body stream already read`, and it is
  recorded rather than papered over.

## What is still open

- `return_call_ref` belongs to the typed-function-references proposal.
- The compile-error wordings above.
- Everything else row 41 names: SIMD, threads and shared memory, exceptions,
  GC, several memories, 64-bit memories, and compiling while it loads.
