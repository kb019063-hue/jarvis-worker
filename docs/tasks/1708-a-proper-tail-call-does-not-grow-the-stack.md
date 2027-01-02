# A proper tail call does not grow the stack

**The title** since Phase 1708 ([phase](../phases/1708-a-proper-tail-call-does-not-grow-the-stack.md),
[finding](../findings/1708-every-call-level-was-a-native-activation.md)): a `return` whose
expression is a call in one of the tail shapes — an identifier, a member, a nested call, a tagged
template — is staged into the pending-sync-call slot and answered `Flow::TailCall`; the body loop
rebinds the recorded callee into the running frame and runs it there, so the chain stays at one
native frame and one live environment for its whole length. `f(1,000,000)` completes where the
cap was 20,000. §14.16's tail positions are kept: a try's guarded block never tails (the throw has
to stay catchable), its catch arm tails when no finalizer settles the completion, and a try with a
finalizer keeps every arm ordinary.

**Still open:** tail positions in loops (§14.7.4.3, the graded set's loop-shaped `tco.js`); tail
calls out of a generator or an async function (the gate excludes them).

## Files

`src/js/JsEval.cpp`, `include/litebird/js/JsInterpreter.hpp`, `tests/suites/1708-a-proper-tail-call-does-not-grow-the-stack.cpp`,
`tests/suites/836-recycled-call-frames-and-direct-dispatch.cpp`, `tests/suites/1206-kept-frames-keep-their-names.cpp`,
`tests/js-conformance/deep-nesting.dat`

## Described in

`docs/phases/1708-a-proper-tail-call-does-not-grow-the-stack.md`, the sections of the
specifications: ECMA-262 §10.2.3, §14.6.2, §14.16, §14.15, §13.2.8.

## Note

Measure against `build/litebird --run-js 'function f(n) { if (n === 0) return "bottom"; return
f(n - 1); } console.log(f(1000000));'` — it must print `bottom`, where Node v22.22.3 also
completes and the tree at `ffb8c8f10` throws `RangeError` at 20,000. The graded set
(`python3 tools/conformance/run_test262.py`) holds the tagged-template shapes as `tco-call.js` and
`tco-member.js`.
