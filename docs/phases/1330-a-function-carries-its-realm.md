# Phase 1330 — a function carries its realm

**Phase 1330** ([task](../tasks/aggregateerror-exists-since-phase-285.md),
finding [1330](../findings/1330-the-prototype-fallback-asked-the-current-realm.md))
gives every function the realm it was made in (§10.2.4 `[[Realm]]`) and makes
`GetPrototypeFromConstructor` (§10.1.14) ask the newTarget for it. The
prototype fallback no longer answers with whichever realm happens to be
current, so a cross-realm `Reflect.construct` through a newTarget whose
`prototype` is not an object lands on the newTarget's realm's intrinsic —
deterministically, in the page's own realm tests as much as in the frame's.

## What was wrong

The fallback was `JsIntrinsics::get()`, the thread's current realm. The
current realm moves with every cross-realm call, iframe property read and
harness helper, so the "realm's intrinsic" a construct found depended on
what had run immediately before. test262's 54 `proto-from-ctor-realm`
copies split 16 pass / 38 fail on main: 11 features absent from the
engine, 9 `Intl` constructors owned by Kagu's #1321, and 18 that failed
on this drift — `AggregateError`, the seven error constructors,
`Iterator`, `Function`, `GeneratorFunction`/`AsyncFunction`/
`AsyncGeneratorFunction`, `Float64Array` and `Intl.NumberFormat`.

The probe that found it said the same construct two ways in one script:
inside a helper it read `u=MAIN,n=MAIN`, at the top level the other
realm's prototypes — the helper's `assert` call had switched the current
realm between them.

## What the phase does

- **Records `[[Realm]]` at creation.** `FunctionData::realm` for script
  functions (`JsInterpreter::make_function`, `BytecodeCompiler`),
  `Extra::realm` for natives (`js_make_native`, which sees the realm
  `install()` makes current), and `JsValue::function_realm()` reads them —
  a bound function with its target's, per §10.2.4 step 3. The realm's own
  constructor records the realm being constructed even while its members
  are still being made (`JsIntrinsics`'s constructor sets itself current
  for the one function it creates).
- **`JsValue::default_proto_realm()`** is the §10.1.14 question in one
  place: the newTarget's realm, else the running function's, else the
  current realm. Every default-prototype pick asks it.
- **The picks, one by one:** `js_make_bare_error` takes an optional realm
  and the seven error constructors pass the helper (engine throws still
  take the current realm, which is the executing realm); `AggregateError`
  and `Iterator` ask in their constructors; `Function` and the three
  dynamic constructors set the current realm to their own while they parse
  and make the function — so `new other.Function()` makes an
  other-realm function — and re-home the created cell's prototype through
  the helper when the newTarget's `prototype` was not an object; the
  wrapper constructors route `js_to_object` through it; `Object`, `Map`,
  `Set`, `WeakMap`, `WeakSet`, `Promise`, `RegExp`, `Array`,
  `ArrayBuffer`, `DataView`, `Date` and the typed-array views each default
  through it; `Intl.NumberFormat` finds its realm's prototype through a
  new `JsIntrinsics::intl_numberformat_proto` recorded at install; and
  `js_construct`'s instance objects for script constructors start at the
  constructor's (or newTarget's) realm's `%Object.prototype%`.
- **The ambient realm around a construct is untouched.** Switching it
  would move side effects — an `AggregateError`'s `errors` array is built
  where the standard says, in the constructor's realm — and cost a write
  per construct; only the fallback pick needed the newTarget's realm.

## Measured

- **test262, paired two-binary run** on this tree (base binary from the
  branch point, `test262` at `2e58f87d8350`, `built-ins language annexB`,
  47,967 tests): **39,825 → 39,848, +23 gained, 0 lost.** The 23 are the
  18 above plus `bind/get-fn-realm.js` (a bound newTarget now answers
  with its target's realm by record rather than by luck), `Array.from`
  and `Array.of` through a constructor of another realm, and two more of
  the same family the shared fix reached. The 54-copy probe goes
  **16 → 36 of 56** (the 54 plus a diagnostic and the real
  `AggregateError` copy); what still fails there is the 11 absent
  features and the 9 `Intl` tests of #1321.
- **`tests/suites/1330-proto-from-ctor-realm.cpp`** drives a second
  realm through an iframe (as 452 does): error constructors,
  `AggregateError`, `Function` with its chain, the two dynamic kinds,
  `Float64Array`, `Iterator`, `Intl.NumberFormat`, a bound newTarget
  (§10.2.4 step 3), and the same-realm answers that must not move.
  `make test`: **1,167 suites, all pass.**

## Not in this phase

- The 9 `Intl` `proto-from-ctor-realm` tests stay with Kagu's #1321;
  `BuiltinsIntl.cpp`'s constructor side of that work is not touched here
  beyond recording `intl_numberformat_proto` for the fallback that
  NumberFormat itself already needed.
- Native newTargets beyond functions of a realm (host objects as
  newTarget) are out of scope; all 18 tests construct through
  `new other.Function()`.
- `Proxy`'s two `AggregateError` newtarget tests fail because the engine
  has no `Proxy`, as the task's file has said since Phase 1254.
