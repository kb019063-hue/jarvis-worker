# Object spread and rest copy a Proxy through its traps

`{...source}` and `{...rest} = source` are ECMA-262 §7.3.24 `CopyDataProperties`,
which asks `[[OwnPropertyKeys]]` (step 3), `[[GetOwnProperty]]` on each key in
turn (step 4.a, whose `[[Enumerable]]` decides) and `[[Get]]` for the value
(step 4.b). A Proxy answers all three through its traps (§10.5.11, §10.5.5,
§10.5.8), and since Phase 1323 this engine's Proxy answers them too — but
`copy_data_properties` read the source's own property map, which for a Proxy
is its *target's*:

```js
var log = [];
var p = new Proxy({}, {
  ownKeys() { log.push('ownKeys'); return ['k']; },
  getOwnPropertyDescriptor() { log.push('gopd'); return {value: 2, enumerable: true, configurable: true, writable: true}; },
  get(t, k) { log.push('get:' + k); return 2; }
});
var s = {...p};
// Node v22.22.3: log 'ownKeys|gopd|get:k', s.k is 2
// before Phase 1812: log 'ownKeys', s.k is undefined
```

Six test262 files of `language/expressions/object` measured it at the pinned
`2e58f87d8350` — `object-spread-proxy-*` and `dstr/object-rest-proxy-*` — the
order, the `gopd` a non-excluded key gets, and the `get` a non-enumerable key
does not.

Phase 1812 fixed it in `copy_data_properties` (`src/js/JsEval.cpp`), which both
the tree-walker's object literal and the bytecode VM's `OpObjectSpread` call,
so one change is both paths: a Proxy source is walked with
`js_proxy_own_keys`, `js_proxy_get_own_property_descriptor` and
`js_proxy_get_with_receiver`. test262 **15,669 → 15,678** of 15,686, the six
gained and none lost; suite `tests/suites/1812-…`.

## Files

`src/js/JsEval.cpp` (`copy_data_properties`, `is_own_enumerable_for_copy`),
`src/js/VM.cpp` (`OpObjectSpread` calls the same helper).

## Described in

ECMA-262 §7.3.24 (`CopyDataProperties`), §10.5.5/§10.5.8/§10.5.11 (the Proxy
traps); test262 `language/expressions/object/object-spread-proxy-*` and
`language/expressions/object/dstr/object-rest-proxy-*`.
