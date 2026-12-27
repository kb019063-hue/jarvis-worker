# The object spread and a destructuring rest ask a proxy's `has` trap, and never its `getOwnPropertyDescriptor`

**Done in Phase 1474** ([phase](../phases/1474-the-object-spread-asks-the-own-property-internal-method.md),
[finding](../findings/1474-the-spread-asked-has-and-never-gotownpropertydescriptor.md)):
the object literal's spread and a destructuring rest are one algorithm,
ECMA-262 §7.3.24 `CopyDataProperties`, and the engine's one copy
(`copy_data_properties`, `src/js/JsEval.cpp`, shared by the tree-walker and the
bytecode VM) tested each key with the flattened `has` hook — `[[HasProperty]]`,
the `has` trap for a proxy — where step 6.b.i asks `[[GetOwnProperty]]` of the
source, the `getOwnPropertyDescriptor` trap, whose `enumerable` decides.

It was found by measuring, not by reading: six test262 tests in
`language/expressions/object/` had been failing with `Actual []`, and the
default set was 15,624 of 15,686 (62 fail) on `77a4027`:

```
object-spread-proxy-no-excluded-keys.js                fail  Actual [] and expected [Symbol(), foo, 0] should have the same contents
object-spread-proxy-ownkeys-returned-keys-order.js     fail  Actual [] and expected [Symbol(), foo, 0] should have the same contents
object-spread-proxy-get-not-called-on-dontenum-keys.js fail  Actual [] and expected [a] should have the same contents
object-rest-proxy-ownkeys-returned-keys-order.js       fail  (and the two the rest half shares with these)
object-rest-proxy-gopd-not-called-on-excluded-keys.js  fail
object-rest-proxy-get-not-called-on-dontenum-keys.js   fail
```

`Actual []` was not a wrong order — the copy asked nothing. A proxy of an
empty target copied nothing at all, because `has` forwarded to the empty
target; a key whose descriptor said `enumerable: false` was copied whenever
`has` said yes, and its value read; a key the target did not own was copied
when the `has` trap said yes. `({a, ...rest} = proxy)` came out with an empty
`rest`.

The fix is the walk `Object.assign` has used since Phase 1415: for a proxy
source, `[[OwnPropertyKeys]]` (`js_proxy_own_keys`) in the trap's order, then
`[[GetOwnProperty]]` per key (`js_proxy_get_own_property_descriptor`), skipping
an excluded name before it is described, then `[[Get]]` and
`CreateDataProperty` — and the internal method's invariants come with it
(duplicate keys, a non-extensible target's missing key, a trap throwing, a
revoked proxy) because they are the proxy's own sentences, not a silent skip.

Measured: test262 **15,624 → 15,630 of 15,686, 62 → 56 fail, 0 lost**;
`language/expressions/object` **1,169 of 1,169**; `make test` **1,268 suites**;
js-conformance 1,202/1,203, dom-conformance 678/678, WPT 11,513/11,770 with 0
unlisted, verify-bytecode 1,074/1,074 agree; suite
`tests/suites/1474-the-object-spread-and-rest-ask-the-own-property-internal-method.cpp`,
21 cases each answered by Node v22.22.3 and run on both interpreters.

**Still open, and not this row's:** the bytecode VM does not construct —
`new F()` of a script constructor answers `undefined` in the VM, and
`new Proxy({}, {})` calls the constructor without `new`
(`Constructor Proxy requires 'new'`), while `Reflect.construct` works on both
paths; that is row 104 (the VM's oracle) own gap, measured here. The same row
carries `e.constructor.name` reading `""` in the VM. The other doors of
`CopyDataProperties` this row did not touch: the cross-origin `Window`/`Location`
branch keeps HTML §7.2.3.5's exposed-keys rule, and the executable-string
(`vy`-flagged RegExp) path keeps the snapshot walk.

## Files

`src/js/JsEval.cpp` (`copy_data_properties`, and `is_own_enumerable_for_copy`
beside it), `tests/suites/1474-the-object-spread-and-rest-ask-the-own-property-internal-method.cpp`

## Described in

ECMA-262 §7.3.24 (`CopyDataProperties`), §10.5.11 (Proxy
`[[OwnPropertyKeys]]`), §10.5.5 (Proxy `[[GetOwnProperty]]`); test262's
`language/expressions/object/{object-spread,object-rest}-proxy-*`;
[phase 1415](../phases/1415-object-builtins-over-proxies-keep-their-symbol-keys.md)
(`assign_keys`/`descriptor_for`, the walk this one reuses),
[phase 1416](../phases/1416-the-proxy-follow-through-the-built-ins-answer-through-the-traps.md)
(the same defect in the built-ins)
