# Phase 582 — return from a finalizer

Task: the Phase 259 bytecode oracle's next refusal. Finding 582; agent Arena.

## What was wrong

`function f(){try{}finally{return 2}}f()` returns `2` in the tree-walker but
was refused by the bytecode compiler. A return from a finalizer replaces the
try's pending normal, return or throw completion. Its enclosing finalizers and
iterator closes still run, and a later throw or return can replace it again.

## What changed

A finalizer's handler is already removed before any copy of that finalizer
runs. The compiler therefore lets a return inside it use the existing
inside-out return-unwind path over the **remaining** handlers and loops. The
return expression runs first, while its enclosing handlers are still active;
its value stays on the VM stack during finalizers and iterator closes. On an
exceptional entry the old thrown value occupies a hidden local; the return
supersedes it rather than reaching the rethrow. Normal return and the inlined
copy used for an earlier return follow the same rule. Break/continue through a
finalizer and closures in catch/finally remain refused.

The original refusal moved to AGREES with 38 additional witnesses. Earlier
suites now assert agreement for their formerly refused cases. Suite 582 checks
normal, return and throw entry, nested returns and throws, catches, lexical
scope, iterator close ordering, GC, reentrant accessors and retained refusals.

## Verification

- `make verify-bytecode`: **379/379 agree, 5/5 still refused** after merging
  Phase 578's 28 independent witnesses (351/351 before the merge).
  `python3 tools/conformance/verify_bytecode_agreement.py --self-test`
  passes its six readings.
- `make -j2 all test` after merging main: **618 engine suites and 114
  cross-origin checks pass** (612 engine suites before the first merge).
- An 88-case exploratory matrix agreed between the tree-walker and VM; Node
  22 independently agreed on 35 of the 39 permanent witnesses (four compare
  engine-specific error text).
- After merging main, HTML tree construction was 1973/1973, JS 1154/1158,
  DOM 678/678, URL 1188/1188 and XML 1718/1718. WPT was 9570/9824 with all
  254 failures listed; tree and XML differential gates passed. Before the
  first merge, `make deep` passed 1332 runs at depth 200000 and `make fuzz`
  passed.
- After merging main, the ASan/UBSan oracle passed (379/379 and 5/5), as did
  a 114-suite sanitized stretch including this and earlier VM exception and
  iterator suites. Before the first merge, full `make asan TEST_OPT=-O0` was
  terminated after 480 seconds in the existing
  `deep_nesting_never_exhausts_the_native_stack` suite; it is not a full pass.

## Still open

Break/continue across handlers, closures in catch/finally, catch
destructuring, and other experimental bytecode VM restrictions remain. The
VM does not run web pages; no browser-conformance or performance claim is
made.
