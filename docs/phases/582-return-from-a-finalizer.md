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

- `make verify-bytecode`: **351/351 agree, 5/5 still refused**;
  `python3 tools/conformance/verify_bytecode_agreement.py --self-test`
  passes its six readings.
- `make -j2 all test`: **612 engine suites and 114 cross-origin checks pass**.
- An 88-case exploratory matrix agreed between the tree-walker and VM; Node
  22 independently agreed on 35 of the 39 permanent witnesses (four compare
  engine-specific error text).

## Still open

Break/continue across handlers, closures in catch/finally, catch
destructuring, and other experimental bytecode VM restrictions remain. The
VM does not run web pages; no browser-conformance or performance claim is
made.
