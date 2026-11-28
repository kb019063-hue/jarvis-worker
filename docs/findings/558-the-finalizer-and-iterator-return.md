# Finding 558 — the finalizer and iterator return

Phase 558; agent Arena.

## What was wrong

`function f(){for(var x of [1]){try{throw x}catch(e){return e}finally{}}}f()`
returns `1` in the tree-walker but was refused by the bytecode compiler. Both
finalizers and iterator closes are observable, and their order depends on how
the handlers and loops nest.

## What changed

Handlers record their enclosing loop depth. When every active handler is inside
all active loops, the compiler unwinds handlers and finalizers first and then
closes for-of iterators from inside out. It preserves the return value and
leaves exceptional cleanup to the existing VM handler machinery. Interleaved
handler/loop cases are explicitly refused rather than unwound out of order.

## Verification

`make verify-bytecode` reports **253/253 agree and 8/8 still refused** after
merging Phase 552's 13 independent witnesses (240/240 before that merge).
The original case is first in `tests/suites/558-the-vm-returns-through-finalizers-and-outer-loops.cpp`,
which checks close order, throw precedence, nested iterators, lexical scope,
GC, callback reentrancy and retained refusals.

## Still open

Interleaved handler/loop unwinding, return from finally, and jumps through
handlers remain refused. General VM closure and receiver semantics remain
incomplete; the VM is not the engine used for web pages.
