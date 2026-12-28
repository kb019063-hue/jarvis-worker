# Phase 1268: A frozen property on the prototype stops the write

Row 42, `docs/tasks/what-a-function-is-in-small.md` — the part of it that was
still open: *a property of a prototype that cannot be written does not stop an
assignment to the object that inherits it*. [Finding 1268](../findings/1268-the-walk-asked-the-map-and-not-the-object.md).

## What was wrong

ECMA-262 §10.1.9.1 OrdinarySet step 2.b.i asks the **own descriptor** of the
property the walk finds on the prototype; if it is a data descriptor and
`writable` is `false`, the write is refused and the receiver keeps what it
had. The engine's walk asked the property map's `Writable` bit and nothing
else:

```js
var p = Object.freeze({ x: 1 });
var o = Object.create(p);
o.x = 2;                              // Node v22.22.3 / Chromium 158: 1, false
console.log(o.x, o.hasOwnProperty('x'));   // main 75527ce: 2, true
```

`Object.freeze` is *not* a loop of `defineProperty`. It sets a frozen bit on
the object and leaves the map's `writable` bits where they were; the answer
`writable: false` comes from the bit, at `getOwnPropertyDescriptor`, at an own
`[[Set]]`, at `Object.isFrozen`. So the two roads to a read-only property —
`Object.defineProperty(o, 'x', { writable: false })` and `Object.freeze(o)` —
were one answer at every door but this one, and strict mode did not throw for a
frozen property either, since `[[Set]]` never answered `false`.

The same walk also stepped past an **array's** elements and `length`: an array
keeps its elements beside the property map, so a frozen array on the prototype
was invisible to it (`o[0] = 9` and `o.length = 5` both grew an own property on
the receiver), where the `defineProperty` answer was already right because that
property is in the map.

## What changed

`src/js/JsValue.cpp`, three walks that ask a prototype's property:

- `js_set_with_receiver` — the `super.x = v` and `Reflect.set(o, 'x', v)`
  walk — asks `obj->frozen` beside the map's bit;
- `JsValue::set_property`'s prototype walk asks `proto->frozen` beside it, and
  when the map holds no such entry and the prototype **is an array**, asks its
  own element (a hole is no property) and its `length`: a frozen array refuses
  both, a writable element or length lets the receiver shadow it, as a plain
  data property does;
- the same walk for a native function, whose few own properties are in a side
  table rather than a cell.

No bit was added and nothing is cached: the walk reads the bit the object
already carries, which is what `getOwnPropertyDescriptor` and the own-write
path read.

## Verified

- **20 answers asked of Node v22.22.3 and this engine** through one script
  (`node probe.js` for the reference; the engine through `--run-script` on a
  blank page), in four sections and two closing lines: a frozen property
  sloppy, strict and two levels up; the `defineProperty` read-only, sealed and
  own-shadow controls; a frozen array's index, `length` and an index past its
  end, with a plain array, a sealed array and a hole beside them; `Reflect.set`,
  `Object.assign` (both keys), an inherited accessor with a setter and a getter
  with none; a frozen class prototype, `super.n = 2` over a read-only property,
  a frozen function's own `name`, and `Object.isFrozen`. **All 20 agree**;
  `main` `75527ce` answers **8 of them otherwise** — the three frozen rows of
  §1, the frozen array's index and length, `Reflect.set` and `Object.assign`,
  and the plain `Object.create(frozen)` row of §4, every one of them the same
  fault.
- `tests/suites/1268-a-frozen-property-on-the-prototype-stops-the-write.cpp`
  pins those answers. Built against `main` it fails in its first section, whose
  first three answers are `sloppy 2 true|strict no throw 2 true|two 3 true`
  where the browser has `sloppy 1 false|strict TypeError false|two 1 false`.
- `make -j4 test` → `All 1122 engine test suites passed successfully!`
  (1,121 before the suite).
- `make js-conformance` → `1154/1158`, `make dom-conformance` → `678/678`,
  the same numbers as `main`.
- `make -j2 asan-suite SUITE=tests/suites/1268-…cpp` → the suite passes under
  the sanitizers.
- test262, two builds of the same runner
  (`--binary before=/tmp/before/build/litebird --binary now=build/litebird`):
  `built-ins/Object`, `built-ins/Array`, `language/statements/class` and
  `language/expressions/assignment` — **11,143 passing before and after**, of
  11,392 run (6 skipped: modules), **0 gained and 0 lost**: the suite holds no
  case for a frozen property inherited by an object the case writes through,
  which is why it never saw this one.

## Still open

- A **`Proxy`** on the prototype is not asked, because the engine has none
  (`docs/tasks/what-a-function-is-in-small.md`).
- A frozen property inherited through a **string wrapper** or a Web IDL exotic
  was not surveyed; the three walks above are the ones this engine's `[[Set]]`
  has.
- `Object.freeze` on an object that is **also an array** is refused at the
  index and length doors above; what a frozen array's *prototype chain* says
  about `Array.prototype`'s own indices is not asked by any page measured here.
- The other half of row 42 — async and generator functions having
  `Function.prototype` itself as their prototype — is untouched and stays open
  there.
