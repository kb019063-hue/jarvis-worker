# Finding 1623 — the disposable stacks were not there

**Severity:** conformance. A page that disposes resources explicitly —
`new DisposableStack()`, `stack.adopt(value, onDispose)`,
`await stack.disposeAsync()`, or a `catch` that asks whether what it
caught is a `SuppressedError` — gets a `ReferenceError` here where
Chromium 158 and ECMA-262 give it the stack and the error type.

Measured on the claim base (`5a58280`): `typeof DisposableStack`,
`typeof AsyncDisposableStack` and `typeof SuppressedError` all answer
`"undefined"`, and the pinned test262 corpus
(`2e58f87d8350`) passes 0 of its 219 files across the three
directories — every failure is the missing global. The cause is
absence, not error: the proposal's statements (`using`, `await
using`) were left unimplemented, and the built-ins went with them,
even though the surrounding pieces had landed separately — the two
dispose symbols (Phase 1011), `%IteratorPrototype%[@@dispose]`
(Phase 1062) and `%AsyncIteratorPrototype%[@@asyncDispose]`
(Phase 1592). Node v22.22.3 answers `"undefined"` for the three too,
so there is no Node reading to differ against; the corpus's assertions
are the measure.

Phase 1623 implements the three globals with the error family in
`src/js/BuiltinsObject.cpp`: stacks of (resource, hint, method)
triples branded by class and rooted with the collector,
`adopt`'s callback closure, `use`'s registration-time refusals,
reverse-order disposal chaining failures into `SuppressedError`s
(newest outermost, a single failure thrown as-is), the async walk's
awaited rejection with its state disposed before the first resource
runs and its one `Await(undefined)` when only nullish values were
disposed, the ReferenceError a disposed stack answers registration
with, and SuppressedError as an `[[ErrorData]]` error type whose
`message` exists only when given. Evidence: the corpus directories go
0/219 → 219/219, a 4,920-test differential against the base binary
over Object/Iterator/Promise/Error loses nothing, and suite 1623
pins the behaviours (red on the base, where the globals are absent).
The `using` statements remain a separate slice, on claimed parser
files; the built-ins they will stand on now exist.
