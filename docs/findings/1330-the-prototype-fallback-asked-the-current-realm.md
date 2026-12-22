# Finding 1330: the prototype fallback asked the current realm

**Finding 1330** ([phase](../phases/1330-a-function-carries-its-realm.md)):
`GetPrototypeFromConstructor` (§10.1.14) falls back to "the realm's
intrinsic object named intrinsicDefaultProto" when the newTarget's
`prototype` is not an object — and the engine answered that question with
`JsIntrinsics::get()`, the thread's *current* realm. The current realm is
whatever ran last: it flips with every cross-realm call, every iframe
property read, every harness helper. A cross-realm `Reflect.construct`
therefore got the fallback of whichever realm happened to be current
rather than the newTarget's, and which one that was moved as the script
around the construct moved.

## How it showed up

test262's `proto-from-ctor-realm` family: 54 copies of one test shape —
make a function of another realm, give it a `prototype` that is `null`,
`undefined` or a primitive, construct through it, and the result must hang
under *that* realm's intrinsic. 16 of the 54 passed and 38 failed. Of the
failures, 11 were features the engine does not have (`DisposableStack`,
`WeakRef`, `BigInt64Array`, …), 9 were `Intl` constructors Kagu's
[#1321](https://github.com/kb019063-hue/jarvis-worker/pull/1321) owns, and
18 were this bug: `AggregateError`, the seven error constructors,
`Iterator`, `Function`, the three dynamic function kinds, `Float64Array`
and `Intl.NumberFormat`.

The drift was visible from outside. A wrapper probe that built the same
construct inside a helper function reported `u=MAIN,n=MAIN`; the same
construct at the top level of the same script reported the other realm's
prototypes — the difference was the helper's `assert`, whose call switched
the current realm on the way through. The real `AggregateError` test
failed at its third assertion (`null`) and passed its first (`undefined`)
for the same reason: between the two, `assert.sameValue` had run in
another realm and taken the current realm with it.

## What the fix records

A function now carries the realm it was made in — §10.2.4 `[[Realm]]`:

- `FunctionData::realm` for a script function, stamped at creation
  (`JsInterpreter::make_function`, the bytecode compiler);
- `Extra::realm` for a native, stamped by `js_make_native` from the realm
  that is current while it is made — which `install()` makes the realm
  being installed;
- a bound function answers with its target's (`JsValue::function_realm`
  walks `bound_target`), which is how a bound newTarget still names its
  target's realm (`bind/get-fn-realm.js`).

`JsValue::default_proto_realm()` is §10.1.14 in one answer: the
newTarget's realm when it is a function that knows one, else the running
function's, else the current realm. Every default-prototype pick asks it
instead of the ambient realm: the error constructors and `AggregateError`,
`Iterator`, `Function` and the three dynamic constructors, the wrapper
constructors through `js_to_object`, `Object`, `Map`/`Set`/`WeakMap`/
`WeakSet`, `Promise`, `RegExp`, `Array`, `ArrayBuffer`, `DataView`, the
typed-array views, `Date`, `Intl.NumberFormat`, and the instance objects
`js_construct` makes for script constructors.

Deliberately *not* changed: the ambient realm around a construct stays as
it was. Switching it to the newTarget's realm for the duration would move
side effects — `AggregateError`'s `errors` array, a `Map`'s entries — into
a realm the standard builds them out of, and would cost a thread-local
write on every construct. The fallback pick is the only thing that needed
the newTarget's realm, so that is the only thing that asks for it.

The 9 `Intl` `proto-from-ctor-realm` tests are not part of this finding:
their constructors do not exist yet, and [#1321](https://github.com/kb019063-hue/jarvis-worker/pull/1321)
owns `BuiltinsIntl.cpp`'s side of the family.
