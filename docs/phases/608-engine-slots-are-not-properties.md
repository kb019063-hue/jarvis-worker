# Phase 608: engine slots are not properties

## What was wrong

Engine-internal state was stored as string properties with names beginning with `%` in the object's `PropertyMap`. `DomBindings.cpp` kept DOM slots (`%classList`, `%dataset`, `%style`, etc.) as `"%"+name` properties with `Hidden` flags, and `JsEval.cpp` kept the class/super bookkeeping (`%home`, `%privates`, `%field_keys`) and `Array.prototype`'s `%ObjProto_toString%` the same way. `JsValue.cpp:is_hidden_key` and `BuiltinsArray.cpp:hidden_key` then hid every key beginning with `%` (and `@@`/`__x__`) from `Object.keys`, `JSON.stringify`, `for...in`, `Object.assign`/spread and `getOwnPropertyNames`.

Two faults for one mechanism:

1. **Forgeable:** `el['%classList'] = 5` overwrote the DOM slot, so `el.classList` after `el.classList.add('x')` read `5` instead of the `DOMTokenList`. `method['%home']` is the object `super` is looked up from; assigning to it changed what `super.foo()` found.

2. **Invisible:** a script's own property `m["%x"] = 1` was left out of `Object.keys`, `JSON.stringify`, `for...in`, etc., so `JSON.stringify({a:1, "%x":2})` was `{"a":1}` and `Object.keys({a:1, "%x":2})` was `["a"]`.

`%home` for `super` lived in the same place: `ctor.define_property("%home", ...)` and `fn.define_property("%home", ...)` put the home object in the property table, and `callee.get_property("%home")` read it. A script assignment `method["%home"] = evil` therefore replaced the home.

## What changed

- `include/litebird/js/Heap.hpp`: `JsObject` gains `std::unordered_map<std::string, JsValue> slots` (plus `find_slot` helpers). `JsObject::trace` marks slot values and `release_contents` moves them out. The map is a separate namespace from `PropertyMap`; a script property named `"%x"` is an ordinary entry in `properties` and enumerates normally.

- `src/js/DomBindings.cpp`: `slot`/`set_slot`/`clear_slot` now use `cell->slots[name]` instead of `cell->properties.find("%"+name)`.

- `src/js/JsEval.cpp`: every `"%home"` (and `"%field_keys"`/`"%privates"`) property on class constructors and methods is now `property_cell(true)->slots["home"]` etc. `callee.get_property("%home")` becomes `callee.property_cell()->find_slot("home")`; the `ctor_cell->properties.find("%home")` etc. for field initialization become `find_slot`. `Array.prototype`'s `%ObjProto_toString%` and `DomHtmlBindings.cpp`'s `%svgViewBox` check are also moved to slots.

- `src/js/JsValue.cpp` and `src/js/BuiltinsArray.cpp`: `is_hidden_key`/`hidden_key` no longer hide `"%"` keys. `"%x"` is now ordinary; `"@@"` and `"__x__"` remain hidden (symbol and legacy accessor bookkeeping).

The engine state lives in the cell, not the property table, so no string key is special. Refusing `"%..."` from a script would trade one fault for the other; the fix is to keep the two namespaces apart, as `JSON.rawJSON`'s `internal`/`raw_json_slot` and `JsObject::not_constructor` already did.

## Verification

New suite `tests/suites/608-engine-slots-are-not-properties.cpp` (633 suites total) checks:

- DOM slot isolation: `el.classList.value` stays `"x"` after `el["%classList"]=5`; `el.dataset.foo` unchanged; script `"%classList"` property is own, enumerable, configurable, writable, in `Object.keys`/`getOwnPropertyNames`/`in` and `getOwnPropertyDescriptor`, and `JSON.stringify` includes it.
- Script `"%x"` enumeration: `JSON.stringify`, `Object.keys`, `getOwnPropertyNames`, `hasOwnProperty`, `in`, `getOwnPropertyDescriptor` (enumerable/configurable/writable true), `for...in`, `Object.assign`, spread, and `delete`.
- `super` not forgeable: `class B/D` and object-literal `super` still return correct values after `d["%home"]="evil"`, `method["%home"]=evil`, `obj["%home"]=evil`; before forging `hasOwnProperty("%home")`/`getOwnPropertyDescriptor`/`in`/`getOwnPropertyNames` are false/undefined, after forging they reflect the script property but super still uses the slot.
- Private fields survive forging of `"%privates"`/`"%field_keys"`: `new Priv().getX()` stays `42`; before forging `hasOwnProperty("%privates")` is false.
- `Array.prototype.toString` slot not visible (`hasOwnProperty`/`in`/`getOwnPropertyDescriptor` false) but `Array.prototype.toString` still falls back to `%Object.prototype.toString%` when `join` is missing.

`make test` 633/633, `make build/litebird` super/DOM checks pass, `python3 tools/ci/check_docs.py` and `check_suites.py` 0 failures. No other open PR claimed these files for new `main` properties; file overlap with `#599`/`#605` on `JsOps.cpp` is on existing files and allowed.

## What is still open

`"@@"` and `"__x__"` remain hidden via `is_hidden_key`/`hidden_key` because this engine represents `Symbol` keys as `"@@..."` strings and legacy `__get_x__` markers. Making `m["@@bar"]` or `m["__foo__"]` visible is the separate symbol-key row (row 44). This phase only moves the `"%"` namespace.
