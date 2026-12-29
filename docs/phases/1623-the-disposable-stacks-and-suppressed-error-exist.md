# Phase 1623: the disposable stacks and SuppressedError exist

The Explicit Resource Management built-ins
([finding 1623](../findings/1623-the-disposable-stacks-were-not-there.md)).

## What was wrong

`DisposableStack`, `AsyncDisposableStack` and `SuppressedError` were
absent — never implemented, rather than misimplemented. Measured on
the claim base (`5a58280`): the three answer `"undefined"` to `typeof`,
and the pinned test262 corpus (`2e58f87d8350`) passes **0 of 219** in
`built-ins/DisposableStack` (93), `built-ins/AsyncDisposableStack`
(104) and `built-ins/SuppressedError` (22), every failure the missing
global. The pieces around them had landed piecemeal — the dispose
symbols in Phase 1011, `%IteratorPrototype%[@@dispose]` in Phase 1062,
its async twin in Phase 1592 — but the stacks those discoveries were
made for did not exist, and neither did the error type their failure
chains are made of. A page that uses explicit resource disposal today
(`new DisposableStack()`, `stack.adopt(x, dispose)`, a caught
`SuppressedError`) got a `ReferenceError`. Node v22.22.3 also answers
`"undefined"` for the three, so the measure is the corpus's own
assertions, not a Node differential.

## The fix

All in the error family's file (`install_error_builtins` in
`src/js/BuiltinsObject.cpp`, which gains
`install_resource_management_builtins`), with two `ObjectClass` brands
in `include/litebird/js/Heap.hpp`:

- **SuppressedError** (§20.5.8): an `[[ErrorData]]` object under
  OrdinaryCreateFromConstructor's prototype rules — the newTarget's
  `prototype` when it is an object, else the intrinsic of the
  newTarget's realm (`stack_intrinsic_proto`, the AggregateError
  pattern). `message` is defined (ToString'd) only when not undefined,
  then `error`, then `suppressed`, each a non-enumerable data property;
  `Object.getPrototypeOf(SuppressedError) === Error`, and the inherited
  `stack` accessor reads it like any other error.
- **The stacks** hold `(resource, hint, method)` triples in an internal
  record rooted through `trace_extra`, branded by class. `adopt(value,
  onDispose)` stores the callback-and-value closure (called with an
  undefined receiver and the value); `use` goes through
  CreateDisposableResource — non-objects and objects with no dispose
  method are TypeErrors at registration, nullish values record nothing
  (sync) or a method-less entry (async); `defer` stores its callable.
  `move` transfers the backlog to a fresh pending stack.
- **Disposal** runs the backlog backwards. The synchronous walk catches
  each failure and chains it (`SuppressedError(thrown, accumulated)`,
  newest outermost), marks the stack disposed, and throws the chain —
  or the single error as-is. The async walk awaits each answer through
  the same chain into a rejection, marks the stack disposed **before**
  the first resource runs (so a second `disposeAsync` answers a fresh
  resolved promise), rejects rather than throws on a bad receiver, and
  performs the standard's one `Await(undefined)` when nothing was
  awaited but nullish entries were disposed — the observable extra
  turn of the job queue.
- Every registration on a disposed stack — adopt, use, defer, move —
  refuses with a **ReferenceError**, as §27 names it; brand failures
  stay TypeErrors. `@@dispose` and `dispose` are one function object
  under two names (likewise async).
- The `disposed` getter is named `get disposed`, as accessor functions
  are.

## Evidence

- test262 at the pinned corpus: `built-ins/DisposableStack` +
  `built-ins/AsyncDisposableStack` + `built-ins/SuppressedError` go
  **0/219 → 219/219**.
- Differential against the base binary over `built-ins/Object`,
  `built-ins/Iterator`, `built-ins/Promise` and `built-ins/Error`
  (4,920 tests): **0 lost, 0 gained** — the two constant failures on
  both sides are unchanged. (First cut lost four: `Error.isError` and
  the `stack` getter both expect a SuppressedError to carry
  `[[ErrorData]]`; the klass fix restored them.)
- Suite `1623-disposable-stacks-and-suppressed-error.cpp` pins the
  behaviours in engine form (registration refusals, the chain's shape
  both ways, move and its subclass answer, the upfront async state,
  the extra turn for nullish-only disposal). It is red on the base —
  the globals are absent — and green here.
- `make test`: all **1384 engine suites + 114 cross-origin checks**
  pass. In this two-core sandbox a single-process run aborts partway
  on timing-sensitive tests under load — the untouched base aborts
  the same way, at a worker-scope test — so the run was taken in two
  stretches cut at the iframe depth-cap suite (1238 + 146 suites,
  every one accounted for; that suite passes alone and at the head
  of its stretch).

## Still open

The `using` and `await using` statements that stand on these built-ins:
their parser and interpreter files are claimed by other work, so they
are a slice of their own. The built-ins they need now exist, with the
algorithms (AddDisposableResource, DisposeResources, the hint rules)
in the shape the statements will call.
