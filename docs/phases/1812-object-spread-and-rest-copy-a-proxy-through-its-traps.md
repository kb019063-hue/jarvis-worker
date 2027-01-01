# Phase 1812 — object spread and rest copy a Proxy through its traps

Agent: Whinchat. Finding 1812. A row of the task table written with this
phase, from a measurement of the pinned test262 set: six files of
`language/expressions/object` failed on one helper, and the helper is the
`CopyDataProperties` both the tree-walker and the bytecode VM call. Base
`01681e5` (`main`).

## What was wrong

`{...source}` and `{...rest} = source` are ECMA-262 §7.3.24
`CopyDataProperties`: `[[OwnPropertyKeys]]` (step 3), `[[GetOwnProperty]]` on
each key in turn (step 4.a, whose `[[Enumerable]]` decides), `[[Get]]` for the
value (step 4.b). A Proxy answers all three through its traps (§10.5.11,
§10.5.5, §10.5.8), and since Phase 1323 this engine's Proxy answers them too —
`Object.keys(proxy)` has called the traps for a year of phases. But
`copy_data_properties` did not: it snapshotted `source.own_keys(...)` and then
asked `is_own_enumerable_for_copy`, both of which read the source's own
property map, and for a Proxy that map is its *target's*.

```js
var log = [];
var p = new Proxy({}, {
  ownKeys() { log.push('ownKeys'); return ['k']; },
  getOwnPropertyDescriptor() { log.push('gopd'); return {value: 2, enumerable: true, configurable: true, writable: true}; },
  get(t, k) { log.push('get:' + k); return 2; }
});
var s = {...p};
// Node v22.22.3:    'ownKeys|gopd|get:k', s.k is 2
// before:           'ownKeys',             s.k is undefined
```

A proxy over `{x: 1}` whose `ownKeys` names only `x` copied the target's `x`
without asking either trap, so the value was the target's and not the
proxy's. Six test262 files measured it at the pinned `2e58f87d8350`:
`language/expressions/object/object-spread-proxy-{get-not-called-on-dontenum-keys,no-excluded-keys,ownkeys-returned-keys-order}.js`
and the three `dstr/object-rest-proxy-*` beside them.

## Contract and implementation

**One helper.** `copy_data_properties` (`src/js/JsEval.cpp`) is called by the
tree-walker's `eval_object_literal` and by the bytecode VM's
`OpObjectSpread`, so the change is one function and both paths. A Proxy
source is walked with the engine's own trap entry points —
`js_proxy_own_keys`, `js_proxy_get_own_property_descriptor` and
`js_proxy_get_with_receiver` — in the spec's order: the snapshot of keys, then
per key the exclusion (`excludedItems` of a rest pattern), then
`[[GetOwnProperty]]` (a key whose descriptor is `undefined`, or whose
`[[Enumerable]]` is false, is passed over and its `[[Get]]` never runs), then
the read, written with `CreateDataPropertyOrThrow` as before. A trap that
throws propagates, a revoked proxy throws its `TypeError`, and a proxy over a
proxy asks the inner `ownKeys` again through the ordinary forwarding the
engine already had.

**Nothing else changed.** An ordinary object keeps the snapshot walk it had —
the live enumerability re-check, symbol keys in creation order, the
cross-origin `Window` keys — and the bytecode VM and the tree-walker share the
one answer.

## Verified

The failure first: fifteen expressions whose every expected value is Node
v22.22.3's, asked of `main`'s build (`git worktree` at `01681e5`) and of this
head. On `main`, `{...p}` over a trap-only proxy answered `{}` and the trap log
was `ownKeys` where Node's is `ownKeys|gopd|get:k` — the trap order, the
descriptor read and the value all missing; here all fifteen agree, and the
suite asks each of them of the tree-walker and of the bytecode VM.

| the gate | `main` `01681e5` | this head |
| :--- | :--- | :--- |
| test262, the pinned set (`2e58f87d8350`, 15,686 tests) | 15,669 pass, 14 fail | **15,678 pass, 8 fail** (the six gained, none lost; the 8 are the six tail calls of #1708 and two private-field-on-nonextensible cases) |
| `built-ins/Array` | 3,083/3,083 | unchanged |
| `language/expressions/object` | 1,163/1,169 | **1,169/1,169** |

The rest of the gates, measured on this head and unmoved but for WPT's two:

| the gate | this head |
| :--- | :--- |
| `make js-conformance` | 1,203/1,203 |
| `make dom-conformance` | 678/678 |
| `make url-conformance` | 1,188/1,188 |
| `make xml-conformance` | 1,718/1,718 |
| `make diff-trees` | 1,500/1,500, 0 differ (both scriptings) |
| `make diff-xml` | 3,000/3,000 round trip |
| `make wpt` | 20,328/20,856 in 521 files, 528 listed, **0 unlisted** (`main` `01681e5`: 20,326 and 530) |
| `make verify-bytecode` | 0 failures |

Suite `tests/suites/1812-object-spread-and-rest-copy-a-proxy-through-its-traps.cpp`:
the fifteen expressions — the trap order of a spread and of a rest, `gopd` not
called for an excluded key, `get` not called for a non-enumerable one, the
`ownKeys` order kept, symbol keys copied, a proxy over an array, a proxy over a
proxy, a revoked proxy's `TypeError`, a throwing `get`'s message, and the
`{...p, a: 9}` precedence.

`make test`: 1,033 suites pass, then the run aborts at suite 906's timing
budget (`getcomputedstyle_with_many_container_rules`, 200 ms for its 2-rule
window) — the sandbox's own, which `main`'s tree aborts at here as well.

## Still open

Nothing of this row. What the same helper still does not do is the `$262`
harness' `createRealm`, which would let the cross-realm `Window` case be
measured from a second realm (row 55's own remainder).
