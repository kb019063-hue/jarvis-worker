# `AggregateError` exists since Phase 285

**`AggregateError` exists since Phase 285** ([`docs/phases/285-an-error-that-collects.md`](docs/phases/285-an-error-that-collects.md), finding 290): it was the one error type of §20.5.7's eight that the library did not install, so `typeof AggregateError` was `undefined` and test262's `built-ins/AggregateError` was 0 of 25. `Promise.any` had been pretending: on total rejection it made a plain `Error`, hid `name: "AggregateError"` on it and hung `errors` off it, so the value was neither an `AggregateError` nor an instance of one, and its `errors` was a slot per input — `[undefined]` for an empty list, a hole for every input that never rejected. The constructor is now installed beside the other seven (its prototype made on first use, rooted, because the realm's own constructor belongs to another file), message defined only when one was given, and `Promise.any` counts what rejected so an `undefined` reason is kept apart from one that has not settled.

**Still open:** the four tests left need `Proxy`, `$262`, or a deletable global (next row)

## Files

`src/js/BuiltinsObject.cpp` (`install_error_builtins`), `src/js/Promise.cpp` (`promise_any`), `include/litebird/js/JsOps.hpp`

## Described in

`docs/phases/285-an-error-that-collects.md`, `docs/findings/290-aggregate-error-did-not-exist.md`

## Note

Node v22.22.3 is the oracle; test262 `built-ins/AggregateError` 0/25 → 21/25
