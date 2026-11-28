# Phase 558 — the VM returns through finalizers and outer loops

Task: the Phase 259 bytecode oracle's next refusal, return from catch through
finally inside for-of. Finding 558; agent Arena.

## What was wrong

`function f(){for(var x of [1]){try{throw x}catch(e){return e}finally{}}}f()`
answers `1` in the tree-walker but the bytecode compiler refused it. A return
from a loop body must run an inner finalizer before closing that loop's
iterator. A finalizer throw wins over a later close failure; a close failure
replaces an otherwise normal return.

## What changed

Each active catch/finalizer handler records the loop/switch depth at its entry.
The compiler allows the existing inside-out handler return path only when
**all** active handlers are inside **all** active loop/switch contexts. It
runs each finalizer, then closes enclosing for-of cursors inside out, and only
then returns the rooted value. A throw already pending from a finalizer uses
the VM's existing exceptional cursor cleanup; a normal close reports errors.

Handlers and loops that interleave need another completion ordering and remain
explicitly refused. The original catch-return and the related try-return
refusals moved atomically into AGREES with 20 additional witnesses. Two
interleaving cases replace them as refusals; earlier suite assertions now use
still-unsupported interleavings.

## Verification

- `make verify-bytecode`: **240/240 agree, 8/8 still refused** before
  merging Phase 552's 13 independent witnesses; **253/253 agree and 8/8
  refused** afterward. The oracle's six self-test readings pass.
- `make -j2 all test` after merging main: **591 engine suites and 114
  cross-origin checks pass**. Suite 558 puts the original refusal first and
  tests close order, nested cursors/finalizers, exceptions, lexical locals,
  GC and reentrant callbacks.
- A 72-case product of catch returns, nested finalizers and iterator-close
  outcomes agreed between the tree-walker and VM.
- After merging main, HTML tree construction was 1973/1973, JS 1154/1158,
  DOM 678/678, URL 1188/1188 and XML 1718/1718. WPT was 9570/9824, with all
  254 failures listed; tree and XML differential gates passed. Before the
  merge, `make fuzz` found nothing and `make deep` passed 1332 runs at depth
  200000.
- After merging main, the ASan/UBSan oracle passed (253/253 and 8/8), as did
  an 87-suite sanitized stretch including this and earlier VM exception and
  iterator suites. Before the merge, full `make asan TEST_OPT=-O0` was
  terminated after 480 seconds in the existing
  `deep_nesting_never_exhausts_the_native_stack` suite; it is not a full pass.

## Still open

Returns where a loop is nested inside an active handler (including loops
between finalizers), return from a finalizer, and break/continue across
handlers remain refused. `for…in`, async or lexical/destructuring for-of
bindings, closures, TDZ and other experimental VM limitations remain. The VM
does not run pages; no browser-conformance or speed claim is made.
