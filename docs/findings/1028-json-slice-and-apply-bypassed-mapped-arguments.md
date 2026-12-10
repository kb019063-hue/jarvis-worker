# `JSON.stringify`, `Array.prototype.slice`, and `apply` bypassed `MappedArguments`

`make_arguments_object` builds every `arguments` object with `make_array`
(`is_array = true`, `klass = ObjectClass::Arguments`), and since Phase 950 a
mapped `arguments` object's parameter bindings live in the environment via its
`MappedArguments` exotic while `array_elements` retains the snapshot taken at
call entry. Phase 1015 closed the iterator fast-path bypass in `JsOps.cpp`, but
three remaining consumers still inspected `is_array()` or `array_elements`
directly:

1. **`JSON.stringify` (`src/js/BuiltinsJson.cpp`)** — `JsonWriter::write_value`
   checked `if (value.is_array())` without excluding `ObjectClass::Arguments`,
   serializing `arguments` as `[1,2,3]` from `js_array_get` instead of an
   object `{"0":1,"1":2,"2":3}` read key-by-key through `MappedArguments::get`.
   The `JsonWriter` constructor's `replacer` allow-list check also tested
   `replacer.is_array()` without excluding `ObjectClass::Arguments`, even
   though ECMA-262 §25.5.2 `IsArray(replacer)` is false for `arguments`.
2. **`Array.prototype.slice` and sibling array methods (`src/js/BuiltinsArray.cpp`)**
   — `dense_path` (which feeds `dense_readable` and `copy_places_into` for
   `slice`, `reverse`, `sort`, `fill`, `copyWithin`, `splice`, `toReversed`,
   `toSorted`, `toSpliced`, `with`, `push`, `pop`, `shift`, `unshift`) checked
   `has_accessors || frozen || sealed || !extensible` without checking
   `cell->exotic` or `cell->klass == ObjectClass::Arguments`. `walk_present_indices`,
   `get_place`, and `Array.prototype.includes` had the same omission, bypassing
   `MappedArguments::get` and `MappedArguments::set`.
3. **`Function.prototype.apply`, `Reflect.apply`, and `Reflect.construct`
   (`src/js/BuiltinsObject.cpp`)** — `array_like_to_vector` checked
   `if (value.is_array()) return value.array_snapshot();`, reading entry-time
   elements directly instead of walking `0..length-1` via `get_property`.

Excluding `cell->exotic` and `ObjectClass::Arguments` from those dense/array
paths routes `JSON.stringify(arguments)` through ordinary enumerable own-key
object serialization (while ignoring `arguments` as an array replacer), routes
`Array.prototype.*` methods through generic property `HasProperty` / `Get` /
`Set` / `DeletePropertyOrThrow`, and routes `array_like_to_vector` through
`get_property` while keeping plain array fast paths untouched.

How it was verified: `tools/watch/try.sh` against Chromium 158 on the
4,533-line `ar.js` probe (`490 → 339` differing lines, `151` mended, `0` lost;
all remaining differences are Task 75's `length`-past-end and length-truncation
cases) and a 51-line extended probe covering duplicate parameters, `undefined`/function
slots, non-enumerable/deleted/getter indices, `Array.prototype.{reverse,sort,fill,copyWithin,splice,includes,toReversed,toSorted,with,toSpliced,pop,shift,unshift}`,
`Reflect.apply`, and `Reflect.construct` (`36 → 2` differing lines, `34`
mended, `0` lost; the 2 remaining lines are generator `function*` parameter
mapping, which `Generator.cpp` does not implement on `main`).

## The suite

`tests/suites/1028-a-mapped-arguments-object-to-json-slice-and-apply.cpp`
verifies `JSON.stringify` (mapped writes, strict/rest/default unmapped forms,
duplicate parameters, `undefined`/function omission, extra/sparse keys,
`delete`, `defineProperty` writable/non-enumerable/getter, `Object.freeze`,
`setPrototypeOf(arguments, Array.prototype)`, replacer exclusion and
allow-lists, `toJSON`), `Array.prototype.slice` and sibling mutating/copying
`Array.prototype` methods, `Function.prototype.apply`, `Reflect.apply`,
`Reflect.construct`, and plain-array controls against Node v22.22.3 and
Chromium 158.
