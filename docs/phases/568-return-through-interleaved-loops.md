# Phase 568 — return through interleaved loops

Task: the Phase 259 bytecode oracle's next refusal. Finding 568; agent Arena.

## What was wrong

`function f(){try{for(var x of [1]){try{throw x}catch(e){return e}finally{}}}finally{}}f()`
returns `1` in the tree-walker, but the bytecode compiler refused it. An
iterator between two handlers must close **after** the inner finalizer and
**before** the outer one. If the close throws, the still-active outer handler
must see it; the already-exited inner handler must not.

## What changed

The compiler uses the loop depth recorded by each active return handler. After
computing the return value, it walks handlers inside out, closing the for-of
cursors entered since the next handler before leaving that handler. Catch
handlers are removed, finalizers run at the depth where they were entered,
and any remaining cursors close inside out. The VM's existing exceptional
cleanup preserves a pending throw over close errors, and close errors replace
normal returns. The value remains on the VM stack as a GC root.

The first two refusals moved to AGREES along with 35 witnesses. Suite 568
checks nested interleavings, close and finalizer error precedence, outer catch
and scope, GC, and reentrant getters. The earlier suites' refusal assertions
now cover finalizer returns, which remain unsupported.

## Verification

- `make verify-bytecode`: **312/312 agree, 6/6 still refused** after merging
  Phase 563's 22 independent witnesses (290/290 before that merge).
  `python3 tools/conformance/verify_bytecode_agreement.py --self-test`
  passes six readings.
- `make -j2 all test` after merging main: **608 engine suites and 114
  cross-origin checks pass** (596 engine suites before the first merge).
- An additional 47-case matrix and a 16-case nested-interleaving throw matrix
  agree between the tree-walker and VM; the suite retains six nested cases.
  Node 22 independently agrees on 34 of the 37 oracle witnesses (the other
  three contain engine-specific TypeError text).
- After merging main, HTML tree construction was 1973/1973, JS 1154/1158,
  DOM 678/678, URL 1188/1188 and XML 1718/1718. WPT was 9570/9824 with all
  254 failures listed; tree and XML differential gates passed. Before the
  merge, `make deep` passed 1332 runs at depth 200000 and `make fuzz` passed.
- After merging main, the ASan/UBSan oracle passed (312/312 and 6/6), as did
  a 104-suite sanitized stretch including this and earlier VM exception and
  iterator suites. Before the first merge, full `make asan TEST_OPT=-O0` was
  terminated after 480 seconds in the existing
  `deep_nesting_never_exhausts_the_native_stack` suite; it is not a full pass.

## Still open

Return or jumps from finalizers, jumps across handlers, catch destructuring,
and closures in catch/finally remain refused. The experimental VM still lacks
other JavaScript features and does not run pages; this makes no browser or
speed claim.
