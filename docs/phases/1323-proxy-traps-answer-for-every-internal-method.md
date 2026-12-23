# Phase 1323: the Proxy — traps answer for every internal method

Row: [ROADMAP.md row 9](../../ROADMAP.md), the `Proxy` entry of Language
tier 2; [finding 1323](../findings/1323-proxy-was-not-a-name-a-script-knew.md).

## What was wrong

`globalThis.Proxy` did not exist: `typeof Proxy` was `undefined` and every
`new Proxy(target, handler)` threw. All 310 tests of test262's
`built-ins/Proxy` failed, and the 13 revoked-proxy sentences, the 12 trap
refusal sentences and the receiver-ordering tests had nothing to run against.

## What changed

`src/js/BuiltinsProxy.cpp` (new) implements the whole surface against
§13.3.5–13.3.17 and §26.2: the `Proxy` constructor (`Constructor Proxy
requires 'new'`, non-object targets and handlers refused, `Proxy.length` is
2), `Proxy.revocable` (a `revoke` that is a non-constructor built-in with the
anonymous `name`/`length` shape), and the thirteen traps in spec order —
`get`, `set`, `has`, `deleteProperty`, `ownKeys`, `getOwnPropertyDescriptor`,
`defineProperty`, `getPrototypeOf`, `setPrototypeOf`, `isExtensible`,
`preventExtensions`, `apply`, `construct` — each with its absent-trap forward
and its invariants. `run_trap` answers the revoked question for every op
(`Cannot perform '<op>' on a proxy that has been revoked`, thirteen ops, and
`typeof` of a revoked callable stays `"function"`).

The wiring reaches the places an engine keeps the same questions behind
other names:

- **Dispatch**: `JsValue.cpp` routes `get`/`set`/`has`/`delete`/own-keys/
  define through the proxy's cell; `js_call`/`js_construct` reach the apply
  and construct traps; a proxy in a prototype chain answers through
  `lookup_chain` and the set walk, with the *reader* as receiver.
- **`in` vs `hasOwnProperty`** are kept apart: `has_property` asks the has
  trap; `has_own_property` asks the gopd path (whose invariants throw, as
  §19.2.3.2 asks).
- **The receiver steps of OrdinarySet** run in spec order — target chain
  first, then the receiver's own descriptor (a proxy receiver's gopd trap),
  then the receiver's `[[DefineOwnProperty]]` (its defineProperty trap) —
  and the create path hands the trap the full
  `{value, writable: true, enumerable: true, configurable: true}` shape,
  not a value-only fragment (exported as `js_ordinary_set_with_receiver`).
- **Forwarding reaches targets that are themselves proxies** — gopd,
  defineProperty, preventExtensions and ownKeys recurse into the target's own
  traps, so proxy-of-proxy works for the trap-bearing target and not merely
  the plain one.
- **`Array.isArray`** answers the target's, recursively through proxy
  targets; **`Reflect.ownKeys`** answers the trap's list with symbols in the
  order the trap gave them; **`getOwnPropertyNames`** keeps only the string
  keys; **`Object.keys`** filters by the gopd descriptors, skipping a key
  whose descriptor is undefined (§7.3.23), which was observable the moment
  a trap listed a key the target does not have.
- **`Object.seal`** on a proxy runs the per-key `{configurable: false}`
  defines through the trap, as freeze already did; a String-object target
  forwards its characters through `lookup_chain` (`p[0] === 's'`,
  `Object.create(proxy)[1] === 't'`, `hasOwnProperty(p, '0')` true), and
  defines on a String wrapper refuse with V8's `Cannot redefine property: 0`.
- **Refusal wording**: a proxy's strict-mode set refusal names the proxy as
  `#<Object>` and, on a forward, keeps the target's ordinary sentence with
  the one proxy-shaped variant (`Cannot define property zz, object is not
  extensible`), measured against Node v22.22.3.

## Measures

- **test262** (before/after on the same commit): `built-ins/Proxy`
  **0 → 308 of 310 (99.4%)**; the two that remain are the
  `arguments-realm` pair, whose cross-realm Array identity this single-realm
  engine cannot answer. Across `built-ins/{Proxy,Array,Object,Function,
  Reflect,String,JSON,Math}` (9,182 tests): **404 pass in now and not in
  before; 0 pass in before and not in now.**
- **Suite**: `tests/suites/1323-proxy-traps-answer-for-every-internal-method.cpp`
  (new) — construction, the revocable shape, all thirteen traps, the
  invariants with their V8 sentences, the receiver ordering, forwarding, and
  composition. Mutation-checked: eight hand mutations of the invariants and
  forwards (dropped configurable-over-nc, falsish-set answered truish, the
  delete non-extensible invariant, the lost `this` copy, duplicate ownKeys,
  the preventExtensions measure, revoked-flag ignored) — seven killed, one
  (`cell->set_function_value`) behaviourally equivalent because `proxy_of`
  rebuilds the value from the cell; the line stays as the collector's
  cell-holds-function pairing, the same symmetry a prototype link's cell has.
- **`make test`: 1,167 suites pass.**

## Not in this phase

`Proxy.revocable` across realms (the `arguments-realm` pair), import maps
and top-level `await` — the other entries of row 9 — stay open there.
