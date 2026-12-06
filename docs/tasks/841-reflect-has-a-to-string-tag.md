# `Reflect` has an own `Symbol.toStringTag` of `Reflect`

**Done in Phase 855 (finding 855)**, which made the change without naming this
row: `Reflect` had no `Symbol.toStringTag`, so
`Object.prototype.toString.call(Reflect)` answered `[object Object]`. Node
v22.22.3 has an own property, `{ value: 'Reflect', writable: false,
enumerable: false, configurable: true }`. Test262
`built-ins/Reflect/Symbol.toStringTag.js` was the failing test.

The row stayed open after #855 was merged. #869 found it so and changes no
engine file. On `main` at `e145cf2` the engine and Node v22.22.3 answer the
same to `Object.prototype.toString.call(Reflect)`, to
`Object.getOwnPropertyDescriptor(Reflect, Symbol.toStringTag)`, to
`Reflect.hasOwnProperty(Symbol.toStringTag)`, to the list of `Reflect`'s own
symbols, and to `delete` and a later assignment of the tag. Suite 855 passes
there, and test262 `built-ins/Reflect` passes 143 of 153, the ten that fail
naming `Proxy`. #869 strikes the row through.

## Files

`src/js/BuiltinsObject.cpp` (the `Reflect` object was created with no tag; it
is set where `Reflect` is made, the way `JSON` and `Math` do:
`json.define_property("@@toStringTag", …, PropertyMap::Configurable)` in
`BuiltinsJson.cpp`, and the same for `math` in `BuiltinsNumber.cpp`). The file
`BuiltinsObject.cpp` was named by #828, merged on 6 December 2026.

## Described in

Node v22.22.3 (measured), ECMA-262 §28.1 (`Reflect[@@toStringTag]`), Phase 841 finding 841
