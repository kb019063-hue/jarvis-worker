# An error a built-in throws belongs to the built-in's realm, and a call gives the caller's realm back

**An error a built-in throws belongs to the built-in's realm, and a call
gives the caller's realm back** since Phase 1530
([phase](docs/phases/1530-a-call-runs-in-the-realm-of-the-function-it-calls.md),
[finding](docs/findings/1530-the-realm-a-call-ran-in-was-whichever-ran-last.md)):
§9.4's current Realm Record followed neither the call nor the function that
was running. A built-in never made its own realm current, so
`other.Function.prototype.apply` threw the *caller's* `TypeError`; and a
script function's realm was set on entry and never given back, so the two
`[[Construct]]` steps after a constructor's body — the refusal of a derived
constructor that returned a non-object, and the read of an uninitialized
`this` — threw the *callee's* error where the caller's was right. Four
test262 tests of the graded set at `2e58f87d8350` measured it, two asking
for each direction, and the graded set is 15,639 → 15,643 with none lost.

`CallRealmScope` is the whole of it: every call entry point in
`src/js/JsValue.cpp` (`call_with_this`, `construct`, `construct_as_super`,
`construct_for`) opens one on `function_realm()` — the `[[Realm]]` Phase
1330 recorded — and its destructor gives the caller's back, which is what
holds while a throw is in flight. `js_caller_realm()` names the realm that
will be current again, and `finalize_derived_constructor` uses it for its
two errors.

**Done in Phase 1622** ([phase](../phases/1622-a-coroutines-await-and-return-convert-in-its-own-realm.md), [finding](../findings/1622-the-driver-converted-in-the-resumers-realm.md)) for a resumed coroutine: the driver of an async function converts its `await` and `return` values in the function's realm, so a revoked proxy's `TypeError` is the frame's, as Chromium 158 answers. A resumed generator's body was already right: its thread keeps its realm, and an async generator's `yield` and `return` were right too.

**Still open:** the realm of a *promise job* that is not a coroutine's: a reaction, a thenable job and a resolve function were measured right in Phase 1622's probes (a cycle, a frame resolve function called from a page job, a frame native bound into a page reaction, a frame thenable), so what is left is unmeasured, and a row of its own when something measures it.

## Files

`src/js/JsValue.cpp` (the four call entry points), `include/litebird/js/JsOps.hpp`
and `src/js/JsOps.cpp` (`CallRealmScope`, `JsIntrinsics::current`,
`js_caller_realm`, `js_throw_error_in_realm`), `src/js/JsEval.cpp`
(`finalize_derived_constructor`),
`tests/suites/1530-an-error-a-built-in-throws-is-its-own-realms.cpp`

## Described in

ECMA-262 §9.4 (the current Realm Record is the `[[Realm]]` of the running
execution context's Function), §10.2.4 (`[[Realm]]`), §10.2.1.4 (the two
steps of `[[Construct]]` after the body), §20.2.3.1 (apply) and §7.3.18
(CreateListFromArrayLike); test262
`built-ins/Function/prototype/apply/*-realm.js` and
`built-ins/Function/internals/Construct/derived-*-realm.js` at
`2e58f87d8350`.

## Note

Two realms in one page come from an `<iframe>`: `document.getElementById('f').contentWindow`,
which is what the test262 host hooks' `$262.createRealm()` uses and what
suites 452 and 1330 drive. A probe that does not name both realms cannot see
this defect at all — in one realm every error is that realm's either way.
