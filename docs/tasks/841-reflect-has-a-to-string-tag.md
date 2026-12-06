# `Reflect` has an own `Symbol.toStringTag` of `Reflect`

**Still open.** `Reflect` has no `Symbol.toStringTag` here, so
`Object.prototype.toString.call(Reflect)` answers `[object Object]`. Node v22.22.3
has an own property, `{ value: 'Reflect', writable: false, enumerable: false,
configurable: true }`. Test262 `built-ins/Reflect/Symbol.toStringTag.js` is the
failing test.

## Files

`src/js/BuiltinsObject.cpp` (the `Reflect` object is created with no tag; set it
where `Reflect` is made, the way `JSON` and `Math` do:
`json.define_property("@@toStringTag", …, PropertyMap::Configurable)` in
`BuiltinsJson.cpp`, and the same for `math` in `BuiltinsNumber.cpp`). The file
`BuiltinsObject.cpp` is named by open PR #828.

## Described in

Node v22.22.3 (measured), ECMA-262 §28.1 (`Reflect[@@toStringTag]`), Phase 841 finding 841
