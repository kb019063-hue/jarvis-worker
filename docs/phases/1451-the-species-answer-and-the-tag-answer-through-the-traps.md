# Phase 1451: the species answer and the tag answer through the traps

Follow-through of [ROADMAP.md row 9](../../ROADMAP.md), the `Proxy` entry of
Language tier 2, after [Phase 1416](1416-the-proxy-follow-through-the-built-ins-answer-through-the-traps.md);
[finding 1451](../findings/1451-the-writes-into-the-species-answer-skipped-the-mop.md).

## What was wrong

Phase 1416 routed the built-ins' *reads* through the traps. The *writes* into
what `ArraySpeciesCreate` hands back still had a private path: the engine's
`create_data_property_or_throw` took a cell fast path (`cell && cell->is_array`)
that happened to match the proxy cell, so the fill of `splice` wrote the proxy's
own array storage and never ran the defineProperty trap. Two observables fell
out of one defect:

- `property-traps-order-with-species` — the log the test pins is
  `defineProperty, defineProperty, set, getOwnPropertyDescriptor, defineProperty`;
  the engine answered `getOwnPropertyDescriptor, getOwnPropertyDescriptor, set,
  getOwnPropertyDescriptor, defineProperty` (a descriptor consult where the
  spec asks the define, and no trap at all in the fill).
- `create-species-length-exceeding-integer-limit` — the walk dies on the
  species answer's throwing defineProperty trap; with the storage write the
  throw never came and the walk ran to the 9e15 place — a hang, measured at
  20.5 million `has` calls before the timeout.

The tag had the same shape on the read side: `Object.prototype.toString`'s
builtin tag asked `cell->klass` / `cell->is_array`, questions the proxy cell
does not answer for, so a proxy of an array was "[object Object]" where the
language answers "[object Array]" (`Array.prototype.toString` hands a proxy
whose `join` is not callable to `%Object.prototype.toString%`, and test262's
`toString/non-callable-join-string-tag` walks the revoked pair through the
same door).

## What changed

- **`src/js/BuiltinsObject.cpp`** — `js_create_data_property_or_throw` (new):
  CreateDataPropertyOrThrow with Throw on, beside the existing
  `js_create_data_property`. For a proxy it builds the full
  `{value, writable, enumerable, configurable: true}` descriptor and calls
  `define_from_descriptor(..., should_throw=true)`, which routes to
  `js_proxy_define_descriptor` — a falsish trap refuses with the proxy's own
  sentence (`'defineProperty' on proxy: trap returned falsish for property
  '0'`, measured against Node v22.22.3), and the target's invariants run as
  they do for any definition.
- **`src/js/BuiltinsArray.cpp`** — `create_data_property_or_throw` routes a
  proxy to the new helper; the storage fast path keeps everything else.
  `fill_species_result`'s defines and `splice`'s fill therefore dispatch
  [[DefineOwnProperty]] through the answer's traps; `fromAsync`'s
  CreateDataPropertyOrThrow sites (1564, 1591) share the helper.
- **`src/js/BuiltinsObject.cpp`** — `object_tag` asks
  `js_is_array_argument` after the class list and before the "Object"
  fallback, so the Array brand is IsArray's unwrapping answer (§20.1.3.6 step
  4's `? IsArray(O)`); a revoked proxy has already thrown from the tag
  lookup, which runs first as it does in Node.
- **`tests/suites/1451-the-species-answer-and-the-tag-answer-through-the-traps.cpp`**
  (new) — the splice trap orders, the falsish sentence, the huge-length
  interruption, the tag answers for proxies of arrays, functions and dates,
  and the revoked throw.
- **`docs/tasks/{aggregateerror-exists-since-phase-285,a-definition-names-the-function-it-makes-and-a-spread-of-a}.md`**
  — the last two "needs Proxy" notes struck: `built-ins/AggregateError` is
  25/25 and `built-ins/Symbol` is 98/98, measured on the pinned corpus.

## Measures

- **test262** (before/after on the same commit): across
  `built-ins/{Array,Object,JSON,Function,Symbol,Reflect,Proxy,Promise}`
  (8,462 tests): **5 pass in now and not in before; 0 pass in before and not
  in now** — `Array/prototype/splice/{property-traps-order-with-species,
  create-species-length-exceeding-integer-limit}`,
  `Array/prototype/toString/non-callable-join-string-tag`,
  `Array/fromAsync/this-constructor-operations`, and
  `Object/prototype/toString/proxy-array`. `language/` (23,015 tests):
  unchanged, ±0.
- **Suite**: mutation-checked — four hand mutations (the proxy dispatch
  dropped, the Throw flag off, the tag's IsArray fallback off, the length Set
  skipped) — **four killed**.
- **`make test`: 1,246 suites pass.**

## Not in this phase

The `create-proto-from-ctor-realm-*` family of `concat`, `filter`, `map`,
`slice` and `splice` asks `$262.createRealm()` — a second realm the runner
does not provide — and the `findLast`/`findLastIndex` `maximum-index` pair
waits on the walk bound, not the MOP. Both stay where they were.
