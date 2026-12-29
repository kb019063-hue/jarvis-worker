# A proxy apply trap receives its arguments in the caller's realm

**Phase 1647** stamps the `apply` trap's argument list with the
*caller's* realm (§10.5.16 step 5: `CreateArrayFromList`, §7.3.18, in
the realm that is running). The callable proxy's entry point is a
native function, so since Phase 1530's `CallRealmScope` it runs with
the proxy's own realm made current — and `JsValue::make_array` reads
that realm's `%Array.prototype%`. A proxy created in a second realm
and called from the first handed its trap a second-realm array, and
the mirror case (a first-realm proxy called from a second-realm
function) handed a first-realm one: in both directions the list
followed the proxy, never the caller. The construct trap already
answered the caller's realm — its entry runs before the realm switch
— so the pair disagreed. Chromium 158 probed across iframe realms in
both directions, plus through `Function.prototype.apply`: the
caller's realm every time, and Litebird now matches byte for byte on
all five probe cases. The suite is
[`tests/suites/1647-a-proxy-apply-traps-arguments-belong-to-the-callers-realm.cpp`](../../tests/suites/1647-a-proxy-apply-traps-arguments-belong-to-the-callers-realm.cpp).

## What changed

In `js_proxy_apply` (`src/js/BuiltinsProxy.cpp`) only: after
`make_array(args)`, if `js_caller_realm()` (Phase 1530: the realm
current again when the innermost call returns) names a realm, the
list's prototype is re-stamped with that realm's `array_proto`. No
scope is entered and nothing runs in the caller's realm — the trap
still executes in its own, as §10.5.16 has it; only the list object
carries the right realm, which is all `CreateArrayFromList` ever
decided. With no call scope on the stack (an internal C++ caller)
the previous behaviour stands.

## Verification

- Pinned test262 (2e58f87d8350): `built-ins/Proxy/apply/arguments-realm.js`
  passes; Proxy + Reflect + Function together 972/972 (before: the
  one arguments-realm failure). Graded set unchanged at
  15,669/15,686 on this base (the directory sits outside it).
- Chromium 158 differential probe (iframe realms): apply from the
  first realm, apply from a second-realm function, apply through
  `Function.prototype.apply`, construct, and same-realm — identical
  answers before/after fix on the four already-correct cases, the
  realm cases flipping to match.
- Suites 1647, 1323, 1416, 1530, 1540, 1622, 434 pass alone;
  `make test` aborts in this sandbox on the rotating worker-startup
  assertion (`module_worker_*` this run, 1,256 suites in), which
  passes alone on this tree — left for CI to judge, as in Phase 1620.
