# `Reflect.ownKeys` and `Object.getOwnPropertyDescriptors` leave out `Symbol.species` on `Promise`, `Array`, `RegExp`, `Map` and `Set`

`Reflect.ownKeys(Promise)` answers `length, name, prototype, resolve, reject,
withResolvers, try, all, allKeyed, allSettled, allSettledKeyed, any, race` — no
`Symbol.species`, where Node v22.22.3 lists it last. The same is true of
`Array`, `RegExp`, `Map` and `Set`; `ArrayBuffer` is the one constructor whose
`Reflect.ownKeys` does list it. `Object.getOwnPropertySymbols`,
`Object.prototype.hasOwnProperty` and `in` report the key on all six, so the
property is there and one list does not see it.

That list is `assign_keys` (`src/js/BuiltinsObject.cpp`). It walks
`object.property_cell()` for the symbol keys, and a native function keeps its
few properties in another table (`loose_properties`), which `own_table` falls
back to and `Object.getOwnPropertySymbols` takes. So every symbol key of a
native function is missing from the three built-ins that take `assign_keys`:
`Reflect.ownKeys` and `Object.getOwnPropertyDescriptors`, which ask for every
key, and `Object.assign`, which asks for the enumerable ones —
`Promise[Symbol('x')] = 1` is not listed, not described and not copied by
`Object.assign({}, Promise)`, where Node does all three.

**Still open:** ~~all of it.~~ **Done in
[Phase 1131](../phases/1131-reflect-ownkeys-lists-the-symbol-keys-of-a-native-function.md)**
([finding](../findings/1131-assign-keys-asked-the-property-cell-for-the-symbols.md)):
Phase 1101 found it while writing the key list that `Promise.allKeyed` and
`Promise.allSettledKeyed` walk — `js_own_property_keys` takes the symbol keys
from `own_table` and lists `Symbol.species` on all six — and Phase 1131 gave
`assign_keys` the same read. The symbols of a native function were missing
from the three built-ins that take `assign_keys` because it walked
`object.property_cell()` alone, where a native function keeps its properties
loose until a cell is made; the walk is `own_table(object, false)` now, the
read `Object.getOwnPropertySymbols` and `js_own_property_keys` were already
taking. Node v22.22.3 is the reference for every answer the suite pins; the
string-key orders the engine answers are its own and did not move, and
test262 (whole `built-ins`, `language`, `annexB`) gained and lost nothing.

## Files

`src/js/BuiltinsObject.cpp` (`assign_keys`, which the three built-ins take;
`own_table`, which `Object.getOwnPropertySymbols` takes)

## Described in

ECMA-262 §10.1.11.1 `[[OwnPropertyKeys]]`, §28.1.9 `Reflect.ownKeys`,
§20.1.2.9 `Object.getOwnPropertyDescriptors`, §20.1.2.1 `Object.assign`;
Node v22.22.3 as the reference

## Note

How to start: have `assign_keys` walk `own_table(object, false)` for the
symbol keys, as `Object.getOwnPropertySymbols` does, and keep what it does
otherwise — the order (every string key, then the symbols in creation order)
and the `enumerable_only` filter. Measure against Node v22.22.3:
`Reflect.ownKeys`, `Object.getOwnPropertySymbols`, `Object.assign` and
`Object.getOwnPropertyDescriptors` on the six constructors, on a native
function with a symbol property of its own, and on an ordinary object, which
must not change. `assign_keys` has three callers and no other reader.

## Checked on `main` at `e310ba6` (Phase 1187)

`Reflect.ownKeys(Promise)` lists `Symbol(Symbol.species)`, and `Array`,
`RegExp`, `Map` and `Set` with it: the read is `own_table(object, false)`,
which Phase 1131 gave `assign_keys`.
[Phase 1187](../phases/1187-the-rows-that-were-already-done.md),
[finding 1187](../findings/1187-the-board-offered-finished-work.md).

**Struck in Phase 1187:** this pull request strikes the row's title through and
leaves the file as it is here.
