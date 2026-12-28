# Finding 1540 — the current realm was asked for the error

**Finding 1540, Phase 1540.** `Function.prototype.call` and `.apply` in
`install_object_builtins` (`src/js/BuiltinsObject.cpp`) threw their
non-callable refusal, and `apply`'s CreateListFromArrayLike refusal in
`array_like_to_vector`, through `js_throw_type_error` — which makes the
error in `JsIntrinsics::get()`, the current realm. Native built-ins are
invoked with the *caller's* realm current, so a foreign realm's apply threw
the caller's TypeError. The methods themselves were already per-realm
objects; only their errors were not.

The fix captures the installing realm's `%TypeError.prototype%` at the
definition site and throws through the two-argument overload, which sets the
error's prototype explicitly (`src/js/JsOps.cpp`). `array_like_to_vector`
takes the prototype as a defaulted parameter so the one realm-owned caller
passes it and the Reflect callers are untouched. This is the third instance
of the same shape in this engine — the `Error.prototype.stack` setter's
home check and TypeError (Phase 1448) were the first — and the general form
is worth stating: **any native installed per realm that throws must capture
its realm's intrinsic at install time**, because at call time the only realm
in reach is the caller's. `js_make_native` records the creating realm on the
function value for `GetFunctionRealm` questions; the capture here is the
same fact taken at the one moment it is certainly known.

Measured on base `0998aa3`: the two cross-realm apply tests gained, none
lost in the graded set (15,643 → 15,645 of 15,686 at the pinned commit), and
`tests/suites/1540-apply-and-call-throw-their-own-realms-typeerror.cpp`
pins constructor and prototype identity for both checks, plus
`Reflect.apply`'s unchanged behaviour. One process note: the first build of
this change appeared not to work because two edits to the same file were
issued in parallel and one overwrote the other; the diff was re-read and
rebuilt before any conclusion was drawn.
