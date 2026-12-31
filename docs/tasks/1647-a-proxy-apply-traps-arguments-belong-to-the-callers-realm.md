# A proxy apply trap receives its arguments in the caller's realm

**The arguments array a proxy's `apply` trap is handed is created by
`CreateArrayFromList` in the realm that is running (§10.5.16 step 5,
§7.3.18): the caller's realm, before the trap is called in its own.**
The callable proxy's entry point is a native function, and since
Phase 1530 a native call runs under a `CallRealmScope` that has made
the callee's realm current — the proxy was created in the other
realm, so `JsValue::make_array` stamps the arguments with the other
realm's `Array.prototype`. The construct trap answers correctly
today (its entry runs before the realm switch), which makes the
apply path the odd one out. Measured on the pinned test262
(2e58f87d8350),
`built-ins/Proxy/apply/arguments-realm.js`: a proxy made in a second
realm whose `apply` trap returns its arguments, called from the
first, must answer an array whose `constructor` is the first realm's
`Array`; Litebird answers the second realm's. Chromium 158 probed
directly (iframe realms, both engines): `apply` arguments are
caller's-realm in Chromium (construct likewise), Litebird's `apply`
takes the proxy-creation realm. Phase 1530's `js_caller_realm()`
names exactly the realm `CreateArrayFromList` wants: the one current
again when the innermost call returns.

## Files

`src/js/BuiltinsProxy.cpp` (the apply entry's argument list)

## Described in

Phase 1647 / finding 1647; ECMA-262 §10.5.16 Proxy `[[Call]]`,
§7.3.18 `CreateArrayFromList`, §7.3.7 `GetFunctionRealm`; test262
`built-ins/Proxy/apply/arguments-realm.js` at the pinned commit.
Phase 1530 for `CallRealmScope`/`js_caller_realm()` this builds on.
(Note: this number first claimed the zipKeyed descriptor-abrupt row
already held by #1646; retitled before any work, per the claim rules.)
