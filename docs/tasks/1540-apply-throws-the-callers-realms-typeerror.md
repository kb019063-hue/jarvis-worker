# `apply` throws the caller's realm's TypeError

**`Function.prototype.apply`'s and `.call`'s refusals were made in the
current realm, not the realm whose method they are.** Both are installed per
realm (`install_object_builtins`, `src/js/BuiltinsObject.cpp`), but the
non-callable check (apply §2, call §2) and CreateListFromArrayLike's
non-object refusal (apply §4) called `js_throw_type_error`, which builds the
error in `JsIntrinsics::get()` — the realm executing when the throw happens.
Called cross-realm, another realm's apply therefore threw this realm's
TypeError: the right name on the wrong constructor.

Two test262 tests measured it, 27–28 December 2026 at the pinned commit
`2e58f87d8350` (graded set 15,643 of 15,686 before):
`built-ins/Function/prototype/apply/this-not-callable-realm` and
`apply/argarray-not-object-realm`, each expecting the *other* realm's
TypeError by constructor. Same-realm calls were indistinguishable, which is
why only the cross-realm pair failed.

Fixed in Phase 1540: the installing realm's `%TypeError.prototype%` is
captured where `call`/`apply` are defined and both checks throw through the
two-argument overload; `array_like_to_vector` takes the prototype as a
defaulted parameter for its one realm-owned caller, leaving `Reflect.apply`
on the current realm's error as before. The graded set gained the pair and
lost none (15,643 → 15,645); `built-ins/Function` stands at 507/509, the
remaining two being the derived-constructor realm pair whose throws live in
files another pull request holds.
[phase](../phases/1540-apply-and-call-throw-their-own-realms-typeerror.md),
[finding](../findings/1540-the-current-realm-was-asked-for-the-error.md).

## Files

`src/js/BuiltinsObject.cpp` (the captured prototype at the
`Function.prototype` install, and `array_like_to_vector`'s parameter),
`tests/suites/1540-apply-and-call-throw-their-own-realms-typeerror.cpp`.

## Described in

ECMA-262 §20.2.3.1 (`Function.prototype.apply`), §20.2.3.3 (`call`) and
CreateListFromArrayLike; test262
`built-ins/Function/prototype/apply/{this-not-callable,argarray-not-object}-realm`
at the pinned commit.
