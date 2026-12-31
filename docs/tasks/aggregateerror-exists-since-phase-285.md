# `AggregateError` exists since Phase 285

**`AggregateError` exists since Phase 285** ([`docs/phases/285-an-error-that-collects.md`](docs/phases/285-an-error-that-collects.md), finding 290): it was the one error type of §20.5.7's eight that the library did not install, so `typeof AggregateError` was `undefined` and test262's `built-ins/AggregateError` was 0 of 25. `Promise.any` had been pretending: on total rejection it made a plain `Error`, hid `name: "AggregateError"` on it and hung `errors` off it, so the value was neither an `AggregateError` nor an instance of one, and its `errors` was a slot per input — `[undefined]` for an empty list, a hole for every input that never rejected. The constructor is now installed beside the other seven (its prototype made on first use, rooted, because the realm's own constructor belongs to another file), message defined only when one was given, and `Promise.any` counts what rejected so an `undefined` reason is kept apart from one that has not settled.

~~**Still open:** with the test262 `$262` object that Phase 1254 gives the runner
([finding](../findings/1254-the-detached-buffer-tests-were-counted-against-the-engine.md)),
two of the tests in `built-ins/AggregateError` fail and the rest pass (23 of 25):
`newtarget-proto-custom.js` and `newtarget-proto-fallback.js`, both for `Proxy`,
which the engine has not.~~ **Nothing is open: 25/25.** **`proto-from-ctor-realm.js` was the engine's and is fixed
by Phase 1330** ([phase](../phases/1330-a-function-carries-its-realm.md)): with
`newTarget` a function of another realm whose `prototype` is `null`, a primitive or a
Symbol, `Reflect.construct(AggregateError, [[]], newTarget)` must take that realm's
`%AggregateError.prototype%`, and a function now carries the realm it was made in
for the fallback to ask (`undefined` was always taken from the right realm, so the
first of the five assertions always passed). The deletable global is still
wanted by the tests of the next row, and is not one of these two. The
`newtarget-proto-*` pair turns on the Proxy's construct fall-through and
GetFunctionRealm's revoked rule — **done in Phase 1416**
([phase](../phases/1416-the-proxy-follow-through-the-built-ins-answer-through-the-traps.md),
[finding](../findings/1416-the-built-ins-bypassed-the-traps-the-proxy-landed-outside-them.md));
25/25 measured again with the tag and species-answer walks of **Phase 1451**
([phase](../phases/1451-the-species-answer-and-the-tag-answer-through-the-traps.md),
[finding](../findings/1451-the-writes-into-the-species-answer-skipped-the-mop.md)).

## Files

`src/js/BuiltinsObject.cpp` (`install_error_builtins`), `src/js/Promise.cpp` (`promise_any`), `include/litebird/js/JsOps.hpp`

## Described in

`docs/phases/285-an-error-that-collects.md`, `docs/findings/290-aggregate-error-did-not-exist.md`, `docs/phases/1330-a-function-carries-its-realm.md`, `docs/findings/1330-the-prototype-fallback-asked-the-current-realm.md`

## Note

Node v22.22.3 is the oracle; test262 `built-ins/AggregateError` 0/25 → 21/25 →
22/25 on main before Phase 1330 → **23/25** with it (the realm test fixed; ~~the
two `Proxy` tests still fail for the absent feature~~ **the Proxy answers for
every internal method since Phase 1323** ([phase](../phases/1323-proxy-traps-answer-for-every-internal-method.md),
[finding](../findings/1323-proxy-traps-answer-for-every-internal-method.md))
**and the pair passes: 25/25, measured at Phase 1416**)
