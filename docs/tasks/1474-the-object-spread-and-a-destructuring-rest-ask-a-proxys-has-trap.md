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

Measured on the merge with `main` `6ac3139`, against a build of `main`
itself: test262 **15,669 → 15,675 of 15,686, 6 gained, 0 lost** (the six
`object-{spread,rest}-proxy-*` tests); js-conformance 1,202/1,203,
dom-conformance 678/678, URL 1,188/1,188, XML 1,718/1,718, diff-trees
1,500/1,500, diff-xml 3,000/3,000, WPT 19,863/20,837 with 0 unlisted,
verify-bytecode 1,074/1,074 agree. Suite
`tests/suites/1474-the-object-spread-and-rest-ask-the-own-property-internal-method.cpp`,
21 cases each answered by Node v22.22.3 and run on both interpreters.
`make test` aborts in this sandbox at
`worker_concurrent_startup_nested_and_clean_shutdown`
(`tests/test_suite.cpp:22662`), as does a build of `main` at the same
assertion, so that run is CI's to grade.

**Still open, and not this row's:** the other doors of `CopyDataProperties`
this row did not touch — the cross-origin `Window`/`Location` branch keeps
HTML §7.2.3.5's exposed-keys rule, and the snapshot walk (the one a getter
that flips a later key's enumerability relies on) is unchanged for ordinary
sources. The bytecode VM's construction, which this row's probes found
(`new F()` answering `undefined`, `new Proxy({}, {})` calling the constructor
without `new`), landed as Phase 1485 while this was open.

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
