# `Reflect.get` and `Reflect.set` use the receiver they are given, since Phase 414

**`Reflect.get` and `Reflect.set` use the receiver they are given, since Phase 414** ([`docs/phases/414-the-receiver-nobody-passed.md`](docs/phases/414-the-receiver-nobody-passed.md), [finding 414](docs/findings/414-the-receiver-was-an-argument-and-a-return-value.md)): §28.1.6/§28.1.13 are `[[Get]]`/`[[Set]]` with a receiver; `Reflect.get` uses `js_get_from_chain`, and `Reflect.set` returns the actual `[[Set]]` result. Phase 414 also found `structuredClone(Symbol())` throwing `TypeError`; its original Phase 252 assertion and an explanatory comment both recorded the wrong answer.

**Closed in Phase 462** ([`docs/phases/462-reflect-set-defines-on-receiver.md`](docs/phases/462-reflect-set-defines-on-receiver.md), [finding 462](docs/findings/462-reflect-set-could-not-define-on-receiver.md)): the receiver-aware path resolves the target descriptor through its prototype chain, calls an inherited setter with the receiver, refuses non-writable data, updates an existing writable receiver data property without changing its attributes, or creates a default own data property without invoking an inherited receiver setter. Creation checks the receiver, not target extensibility; omitted and explicitly `undefined` receivers are distinguished, and typed-array indices keep their exotic behavior. The thread-local setter scope is removed. The standalone Phase 462 suite has 20 Node v22.22.3-derived assertions.

**Still open:** ~~Proxy is absent.~~ **The Proxy answers for every internal method since Phase 1323** ([phase](../phases/1323-proxy-traps-answer-for-every-internal-method.md), [finding](../findings/1323-proxy-traps-answer-for-every-internal-method.md)), and **Phase 1416 routes the built-ins outside it through the same traps** ([phase](../phases/1416-the-proxy-follow-through-the-built-ins-answer-through-the-traps.md), [finding](../findings/1416-the-proxy-follow-through-the-built-ins-answer-through-the-traps.md)): `Reflect.get`/`Reflect.set` on a proxy reach the get and set traps with the receiver they are given (measured Node v22.22.3-exact at 1416). ~~`Symbol.dispose`/`asyncDispose` remain deliberately deferred with `using`~~ **The two symbols are done in Phase 1011** ([phase](../phases/1011-the-well-known-dispose-symbols-exist.md), [finding](../findings/1011-the-two-symbols-were-the-half-that-needed-no-parsing.md)): they are well-known symbols of their own (§6.1.5.1), not surface that waits for `using`, so they were installed beside `Symbol.unscopables` with the attributes the standard gives them. `using` itself is still not parsed, and nothing in the engine disposes through them yet.

## Files

`src/js/BuiltinsObject.cpp` (`Reflect.get`, `Reflect.set`, descriptor lookup), `src/js/JsValue.cpp` (receiver-aware Set, property creation, sparse array descriptors and accessor calls), `include/litebird/js/JsValue.hpp`

## Described in

ECMA-262 §28.1.6, §28.1.13, §10.1.9.2; HTML 2.7.4 StructuredSerializeInternal step 6; `tests/suites/414-reflect-receiver.cpp`, `414-clone-symbol.cpp`, `tests/suites/462-reflect-set-defines-on-receiver.cpp`

## Note

**The receiver is not the target** — test the target descriptor, receiver own descriptor, and the final data property separately; a successful write must not silently change the target or trigger a receiver prototype setter
