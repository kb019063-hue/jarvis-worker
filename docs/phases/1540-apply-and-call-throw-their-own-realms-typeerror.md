# `call`/`apply` throw their own realm's TypeError

**Phase 1540, finding 1540.** `install_object_builtins`
(`src/js/BuiltinsObject.cpp`) puts a fresh `call` and `apply` on each realm's
`%Function.prototype%`, but the lambdas threw with the one-argument
`js_throw_type_error`, whose error is made in `JsIntrinsics::get()` — the
current realm at throw time. Cross-realm, that is the caller's realm:
`other.Function.prototype.apply.call(undefined, {}, [])` threw this realm's
TypeError, and `otherFn.apply(null, false)` threw this realm's from inside
`array_like_to_vector`. The name matched; the constructor did not, and
`assert.throws(other.TypeError, …)` reports exactly that ("got a different
error constructor with the same name").

## What changed (`src/js/BuiltinsObject.cpp` only)

The installing realm's `%TypeError.prototype%` is captured beside the two
definitions — `realm.error_protos[TypeError]`, which the realm's constructor
fills before any installer runs — and both non-callable checks throw through
`js_throw_type_error(message, prototype)`, the overload that places the error
under a given prototype regardless of the current realm. It is the same
capture Phase 1448 made for the `Error.prototype.stack` setter's home, for
the same reason: a native installed per realm cannot re-derive its realm
from global state at call time, because the current realm then is whoever
called it.

For the argument list, `array_like_to_vector` (this file, line 31) gained a
defaulted `JsObject* type_error_prototype = nullptr` parameter: `apply`
passes the capture, and its non-object refusal throws that realm's error;
the other callers (`Reflect.apply` and one more) pass nothing and keep the
current realm's error, unchanged. `Reflect.apply` is its own realm's method
in the same sense, but no graded test asks it cross-realm, and its error
steps are specified from the Reflect object's realm through the ordinary
throw — left alone here rather than widened without a failing test.

Measured on base `0998aa3` at the pinned test262 commit `2e58f87d8350`: the
graded set went 15,643 → 15,645 of 15,686, the two gained tests being the
apply realm pair, none lost. `built-ins/Function` is 507/509.

## Verification

`tests/suites/1540-apply-and-call-throw-their-own-realms-typeerror.cpp`
holds both cross-realm shapes through an iframe's window (constructor and
prototype identity), this realm's own refusals, ordinary call-through, and
`Reflect.apply`'s unchanged refusal.

## Out of scope

The derived-constructor realm pair (`derived-this-uninitialized-realm`,
`derived-return-val-realm`) throws from the evaluator/VM, which other open
pull requests hold (`src/js/VM.cpp`, `src/js/JsEval.cpp`); its errors are
the *current* execution context's by spec, the mirror image of this fix,
and are a separate phase. `Function.prototype.bind`'s non-callable check
throws the same wrong-realm error in principle and has no failing test;
widening the capture to it is left to whoever next touches this install.
