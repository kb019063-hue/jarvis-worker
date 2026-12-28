# Phase 703 — the bytecode oracle sees uncaught exceptions

Task: the bytecode VM's differential oracle since Phase 259. Finding 703; agent Arena.

## What was wrong

The probe called `JsInterpreter::eval` on the AST side, which reports an
uncaught script exception and returns `undefined`. The VM's `eval_bytecode`
propagates the exception. Consequently the oracle could not compare uncaught
script throws, including assignment to a shadowing `const`. The checker also
classified a refusal from message text alone, so a runtime throw whose message
happened to contain the compiler's words could be counted as a refusal.

## What changed

The AST path calls raw `run` under `JsScriptScope`, preserving the outer
script checkpoint of `eval_ast` while allowing thrown JavaScript values to
reach the probe's catch. Successful values are converted after that scope
ends. The VM is compiled once before execution to separate a compiler error
from a runtime throw; `eval_bytecode` then compiles again and executes as
before. The probe tags compiler errors `vm compile-error`, and the checker
only counts its known refusal messages when they have that tag. Missing,
duplicate or interrupted probe output is rejected instead of being compared.
No compiler or VM execution semantics changed.

## Verification

`make verify-bytecode` runs the end-to-end protocol tests and the oracle:
**774/774 agree and 56/56 remain refused**. Twenty-five new direct scripts,
including uncaught primitives, empty and multiline strings, Error objects,
custom conversion, rethrows, finally precedence, iterator cleanup, four
catch-shadow const errors and refusal-like thrown messages, independently
match Node 22.22.3, the AST and the VM. The Python integration test runs the
real binary, checks an actual refusal and verifies that a refusal-like runtime
throw fails the refusal gate. It also rejects incomplete, duplicate and
nonzero-exit output. `--self-test` covers eight line readings and refusal
classification. `make -j2 all test` passes **722 engine suites and 114
cross-origin checks**, including `tests/suites/703-bytecode-oracle-exceptions.cpp`.
The focused ASan/UBSan suite passes. General, JS, DOM, URL and XML
conformance, WPT, tree/XML differential checks and serial `make fuzz` pass;
WPT has 9570/9824 passing with 254 listed failures and none unexpected.

## Still open

A successful AST result is stringified after the script's microtask checkpoint,
but the VM does not run that checkpoint. For
`var v=1,o={toString:function(){return String(v)}};Promise.resolve().then(function(){v=2});o`,
AST and Node stringify to `2` after the checkpoint; the VM currently says
`1`. The integration test checks the AST checkpoint without requiring the VM
to stay wrong. This is a separate VM gap, not fixed here.

Comparisons remain string-based and replace newlines with spaces, so unequal
values can stringify alike; an exception during conversion of a thrown object
is not modelled by the one-line protocol. The probe uses separate interpreters
but a shared document. Refusals still depend on a narrow explicit list of
compiler messages. General VM TDZ, closures, guarded handler jumps and Phase
682's inlined-finalizer concern remain open; the VM is not the browser engine.
