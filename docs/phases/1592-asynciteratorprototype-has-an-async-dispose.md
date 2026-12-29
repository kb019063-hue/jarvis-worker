# %AsyncIteratorPrototype% has an async dispose

**Phase 1592** installs `%AsyncIteratorPrototype%[@@asyncDispose]`
(§27.1.4.2, explicit resource management), the async twin of
`%IteratorPrototype%[@@dispose]` that Phase 1101's family had left
unbuilt: the prototype carried `[@@asyncIterator]` alone, so
`iter[Symbol.asyncDispose]` read `undefined` and disposing any async
iterator was a TypeError from the lookup. The nine pinned-test262
cases in `built-ins/AsyncIteratorPrototype/Symbol.asyncDispose`
measured the absence. Chromium 158 answers present, length 0, name
`[Symbol.asyncDispose]`, descriptor writable / non-enumerable /
configurable — and never throws synchronously: a throwing `return`
getter, a non-callable `return`, a throwing call, a rejected result, and
even a nullish receiver all *reject* the returned promise with the
original reason, while the `return()` call itself fires synchronously
inside the method with no arguments (probed on Chromium 158 and
matched). The suite is
[`tests/suites/1592-async-iterator-dispose.cpp`](../../tests/suites/1592-async-iterator-dispose.cpp).

## What changed

In `install_iterator_builtins` (`src/js/BuiltinsIterator.cpp`), beside
the sync `@@dispose`:

- The method body captures every abrupt completion
  (`js_capture_throw` around the receiver coercion, the `return` get,
  the callable check and the call) and answers
  `Promise::make_rejected(thrown)` — the standard's
  `IfAbruptRejectPromise` — instead of letting it unwind.
- No `return` (nullish from the get) fulfils `undefined`
  (`Promise::make_resolved`).
- Otherwise the result goes through
  `Promise::resolve_from(%Promise%, result)` — adopting thenables and
  promises alike — and a discarded-value `then` handler maps the
  fulfilment to `undefined` while a rejection passes through with its
  reason untouched. No object check on the result, matching the sync
  twin's measured behaviour.
- Installed hidden (`@@asyncDispose` key) on
  `realm.async_iterator_proto`: writable, non-enumerable,
  configurable, length 0, name `[Symbol.asyncDispose]` via
  `js_make_method`.

`src/js/BuiltinsIterator.cpp` also gains the `Promise.hpp` include its
new body needs.

## Verification

- Pinned test262 (2e58f87d8350): `built-ins/AsyncIteratorPrototype`
  directory now fully passes (the 9 `Symbol.asyncDispose` cases:
  +9 over the pre-change scan; AsyncFromSync's 4 poisoned-wrapper
  cases and zipKeyed's close-order case are separate rows, untouched).
- Differential probe against Chromium 158 (sync-observable shape):
  identical answers before/after on the seven failure/success shapes —
  undefined/null receiver, non-callable `return`, throwing getter all
  return a Promise; `return` called synchronously, 0 args, `this`
  bound; primitive result accepted.
- `make -j2 test`: all 1,364 engine suites pass (1592 among them);
  cross-origin suite 114/114. JS conformance corpus 1202/1203 (the
  pre-existing `iteration.dat` case). Graded test262 set unchanged at
  15,667/15,686 — this directory sits outside the graded directories,
  as the Promise directory did for Phase 1535.
