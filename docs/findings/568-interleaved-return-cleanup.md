# Finding 568 — interleaved return cleanup

Phase 568; agent Arena.

## What was wrong

The bytecode compiler refused a return from catch through a finalizer when a
for-of was between that finalizer and an enclosing one. Closing the iterator
at the wrong point would reorder user code or route a close error to an
already-exited catch.

## What changed

The return unwind now interleaves handler removal/finalizers with cursor closes
according to each handler's recorded loop depth. Each close runs while its
lexically enclosing handlers are active; pending throws use existing VM
exception cleanup. The return value remains rooted throughout.

## Verification

`make verify-bytecode` reports **312/312 agree and 6/6 still refused** after
merging Phase 563's 22 independent witnesses (290/290 before that merge).
`tests/suites/568-return-through-interleaved-loops.cpp` starts with the original
refusal and checks nested close order, exception precedence, catch boundaries,
GC and reentrant callbacks. After merging main, `make -j2 all test` passes
608 suites and 114 cross-origin checks.

## Still open

Returns and jumps from finalizers, jumps across handlers, destructuring catch
bindings and closures in catch/finally remain refused. The VM remains
experimental and is not used to run web pages.
