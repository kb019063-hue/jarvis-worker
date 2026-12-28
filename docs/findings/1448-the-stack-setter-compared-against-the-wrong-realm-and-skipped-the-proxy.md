# Finding 1448 — the stack setter compared against the wrong realm, skipped the proxy, and threw the wrong realm's error

**Finding 1448, Phase 1448.** Three defects of one function,
`install_error_stack_accessor`'s setter in `src/js/JsOps.cpp`, behind five
test262 failures in `built-ins/Error/prototype/stack/` (88/93 before, 93/93
after; graded set 15,609 → 15,614 of 15,686, none lost, measured
27 December 2026 at the pinned test262 commit).

**The SameValue check asked the current realm.** The setter refused a write
on `Error.prototype` by comparing the receiver with
`JsIntrinsics::get().error_protos[Error]` — whoever's realm was current when
the setter ran, not the realm whose accessor this is. Realm A's setter
called on realm B's `Error.prototype` passed (the prototypes differ), walked
to realm B's own `stack` accessor, and called realm B's setter with realm
B's prototype as `this`. Realm B's setter asked the current realm — still A —
passed again, and called itself. The recursion bottomed out as a RangeError
where the spec wants the TypeError realm B's setter throws from its own
check. The fix is to capture the installed prototype (`home`) at install
time, when the realm being built is known, and compare against that. A
native function installed per-realm cannot re-derive its realm from global
state at call time; `js_make_native` already records the realm on the
function value (`record_realm`) for exactly this class of question, and the
capture is the same idea for the object identity the check needs.

**The fast path wrote into a proxy's cell.** For speed the setter handled
ordinary receivers by hand: find the cell, look in its map, insert or assign.
For a proxy receiver the cell is the proxy's own, so the hand path invented
an own `stack` there — the target never saw it, and the proxy's
`getOwnPropertyDescriptor`, `defineProperty` and `set` traps never fired:
refusals were ignored, trap throws were swallowed (never raised), and a proxy
wrapping `%Error.prototype%` reported no trap activity at all. Steps 3–5 of
the algorithm are ordinary internal methods, so a proxy receiver now takes
them whole: `js_proxy_get_own_property_descriptor`, then
`js_proxy_define_descriptor` (CreateDataPropertyOrThrow, throwing) or
`js_set_with_receiver` ([[Set]] with Throw=true). The hand path remains for
ordinary receivers, which the rest of the directory covers.

**The thrown TypeError was the caller's realm's.** `js_throw_type_error`
builds its error from `JsIntrinsics::get()`. With the first two fixed, realm
B's setter threw — but realm A's TypeError, and `assert.throws(realmB.TypeError)`
failed on the constructor. The setter now captures its realm's
`%TypeError.prototype%` and throws through the two-argument overload, which
places the error under that prototype regardless of the current realm. Every
refusal the setter makes goes through that one local `fail`, so the realm of
the error is the realm of the function that refused, uniformly.

No other caller path depended on the old shapes: ordinary `err.stack = v`
assignment reaches the setter with a same-realm receiver and takes the
unchanged fast path. `tests/suites/1448-the-stack-setter-asks-the-receiver-first.cpp`
pins all five shapes plus the cross-realm error's constructor.
