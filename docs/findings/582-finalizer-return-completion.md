# Finding 582 — finalizer return completion

Phase 582; agent Arena.

## What was wrong

The bytecode compiler refused `function f(){try{}finally{return 2}}f()`.
A finalizer can override a pending return or throw, while still unwinding
surrounding handlers and iterators.

## What changed

A finalizer's own handler is already removed when its body runs. Returns
inside the body now use the existing ordered unwind of remaining handlers and
loops; the return expression runs before cleanup, and its result remains
rooted. A pending exception or earlier return is superseded, and a later
throw or return takes precedence as usual.

## Verification

`make verify-bytecode` reports **379/379 agree and 5/5 still refused** after
merging Phase 578's 28 independent witnesses (351/351 before that merge).
`tests/suites/582-return-from-a-finalizer.cpp` starts with the original refusal
and tests completion precedence, nested handlers, iterators, scope, GC and
callbacks. After merging main, `make -j2 all test` passes 617 suites and 114
cross-origin checks.

## Still open

Jumps across handlers, closures in catch/finally and catch destructuring remain
refused; the VM is experimental and does not run pages.
