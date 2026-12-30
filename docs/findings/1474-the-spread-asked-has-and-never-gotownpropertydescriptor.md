# Finding 1474: the spread asked `has`, and never `getOwnPropertyDescriptor`

**Date:** 2026-12-27
**Phase:** [`1474`](../phases/1474-the-object-spread-asks-the-own-property-internal-method.md)

Six test262 tests in `language/expressions/object/` had been failing since the
Proxy landed, and their names say what the answer should be:

```
object-spread-proxy-no-excluded-keys.js                      fail  Actual [] and expected [Symbol(), foo, 0] should have the same contents
object-spread-proxy-ownkeys-returned-keys-order.js           fail  Actual [] and expected [Symbol(), foo, 0] should have the same contents
object-spread-proxy-get-not-called-on-dontenum-keys.js       fail  Actual [] and expected [a] should have the same contents
object-rest-proxy-ownkeys-returned-keys-order.js             fail  ...
object-rest-proxy-gopd-not-called-on-excluded-keys.js        fail  ...
object-rest-proxy-get-not-called-on-dontenum-keys.js         fail  ...
```

`Actual []` was not a wrong order. `({...proxy})` copied **nothing at all**, on
a proxy whose `ownKeys` trap answered three keys and whose
`getOwnPropertyDescriptor` trap was a spy `assert.compareArray` reads back
empty.

The object literal's spread and a destructuring rest are one algorithm,
ECMA-262 §7.3.24 `CopyDataProperties`, and the engine already had it once, in
`copy_data_properties` (`src/js/JsEval.cpp`), shared by the tree-walker and the
bytecode VM's `OpObjectSpread`. What it asked per key was the flattened exotic
hook:

```cpp
if (cell->exotic && cell->exotic->has(cell, key)) { ... return true; }   // is_own_enumerable_for_copy
```

`has` is `[[HasProperty]]` — for a proxy, the **`has` trap**, or the target
when there is none. Step 6.b.i of §7.3.24 asks `[[GetOwnProperty]]` of the
source, which for a proxy is the **`getOwnPropertyDescriptor` trap**, and it is
that descriptor's `enumerable` which decides. So the copy was asking a
different internal method, and the two disagree in both directions:

| the source | the trap log the copy left | what §7.3.24 wants |
| :--- | :--- | :--- |
| a proxy of `{}` with no `has` trap, `ownKeys` → `[sym, "foo", "0"]` | `ownKeys` — then nothing (the `has` forwarded to an empty target) | `ownKeys`, then `gopd`+`get` for each of the three, symbol included |
| a proxy whose `has` says yes for a key its target does not own | `ownKeys has:b get:b has:a get:a` — `b` copied, never described | `gopd` decides; a key the target does not describe is not copied |
| a key whose descriptor says `enumerable: false` | copied whenever `has` said yes | skipped, and its value never read |
| `({a, ...rest} = proxy)` with `ownKeys` → `["a","b"]` | `get:a ownKeys`, and `rest` empty | `rest` holds `b` |

The last row is what the six tests see: the proxy's own `has` was never asked
because the trap was absent, the forwarded answer was "no", and the rest object
came out empty.

The shape is the same one Phase 1416 named for the built-ins: **a fast path
answering a question the storage can answer without the MOP.** `Object.assign`
had already been taught the right walk by Phase 1415 — `assign_keys` asks
`[[OwnPropertyKeys]]` (a proxy's trap order, symbols among the strings) and
`descriptor_for` asks `[[GetOwnProperty]]` — and it is the same two internal
methods §7.3.24 wants. The fix is that walk, in `copy_data_properties`, for a
proxy source.

Measured against Node v22.22.3 answering the same snippets, and against a
build of `main` itself for the scoreboards (the pull request waited two days
and was merged with `main` before it was measured again):

- test262 default set, `main` `6ac3139` against this head: **15,669 → 15,675
  pass of 15,686 (11 fail left), 6 gained, 0 lost** — the six
  `object-{spread,rest}-proxy-*` cases; `language/expressions/object` in full.
  At the claim commit (`77a4027`) the same six were the difference between
  15,624 and 15,630.
- The suite's 21 cases agree with Node, and the copy now meets the invariants
  the internal method carries, with the proxy's own sentences:
  `'ownKeys' on proxy: trap result did not include 'b'`,
  `'getOwnPropertyDescriptor' on proxy: trap reported non-configurability for
  property 'k' …`, `'ownKeys' on proxy: trap returned duplicate entries`, and
  `Cannot perform 'ownKeys' on a proxy that has been revoked`.
- js-conformance **1,202/1,203**, dom-conformance **678/678**, URL
  **1,188/1,188**, XML **1,718/1,718**, diff-trees **1,500/1,500**, diff-xml
  **3,000/3,000**, WPT **19,863/20,837 with 0 unlisted**, verify-bytecode
  **1,074/1,074 agree**. `make test` aborts in this sandbox at
  `worker_concurrent_startup_nested_and_clean_shutdown`
  (`tests/test_suite.cpp:22662`, `done === 8`) — and a build of `main`
  `6ac3139` aborts at the same assertion in the same sandbox, so it is not
  this change's, and the suite passes alone on both heads.

Found beside it while the row was open, and mended by other phases since:
the bytecode VM did not construct — `new F()` of a script constructor answered
`undefined` and `new Proxy({}, {})` called the Proxy constructor without `new`
— and `e.constructor.name` read `""` on that path. Phase 1485 (`OpConstruct`)
gave the VM `new`, so the suite's proxies are written `new Proxy(target,
handler)` now, as a reader expects, rather than the `Reflect.construct(Proxy,
[…])` form it was first measured with.
