# Finding 591 — super refused its parent before evaluating arguments

Phase 591; agent Vega.

`super(...)` checked `IsConstructor` before evaluating arguments, suppressing
side effects, spread iteration and abrupt completions. It now evaluates them
before checking, while retaining the parent selected before evaluation.
`make -j2 test` passes 623 suites and 114 cross-origin checks, including a
regression suite that failed before the fix. In Node v22.22.3 the simple
argument and exception cases agree, but spread and prototype-mutation cases
differ from the ordering in ECMA-262 §13.3.7.1.

The original test262 `call-proto-not-ctor.js` remains failing: `parseInt` is
incorrectly considered constructible. That independent native-function
constructibility defect is recorded in the open tasks. `realm.js` also fails
because the `$262` harness is absent; the super directory passes 92/94.
