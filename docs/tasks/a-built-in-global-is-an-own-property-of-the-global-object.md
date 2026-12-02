# A built-in global is an own property of the global object since Phase 404

**A built-in global is an own property of the global object since Phase 404** ([`docs/phases/404-the-global-object-could-not-list-what-it-could-find.md`](docs/phases/404-the-global-object-could-not-list-what-it-could-find.md), finding 404).

**Was:** `'Error' in globalThis` is `true` and `Object.prototype.hasOwnProperty.call(globalThis, 'Error')` is `true`, and `Object.getOwnPropertyDescriptor(globalThis, 'Error')` answers `{writable: true, enumerable: false, configurable: true}`, which is right — but `Object.getOwnPropertyNames(globalThis)` lists only `requestAnimationFrame`, `cancelAnimationFrame`, `queueMicrotask` and `crypto` (Node lists all 128), and `delete globalThis.Error` answers `true` and leaves `Error` in place. `JsIntrinsics::add_global` keeps the library's globals in a vector beside the property map, and the two are not kept in step, so every completeness or enumeration question about the global object — `test262`'s `prop-desc` checks among them — answers for the four that happen to be there. Measured on `cb0b4b2`, found by Phase 285 (finding 290), which is why one of its four remaining test262 cases fails.

**Fixed:** `lookup_fallback` and `assign_hook` each take a name the caller already has, so nothing could ask *which* names the object owns — `Object.getOwnPropertyNames(globalThis)` reported **5** (only the names that were property-table entries) against Node's 129, and `delete globalThis.Error` answered `true` while erasing nothing. Two hooks (`JsObject::own_keys_hook`, `own_property_hook`) let `own_keys`, `[[Delete]]` and `has_own_property` ask, and `Binding::is_builtin` — set once by `mark_all_builtin()` when the environment holds only what the engine declared — keeps the lists apart: a built-in is in `getOwnPropertyNames` and **not** in `Object.keys`, a script's `var` is in both, a `let` in neither. 5 → **78** names; test262 15,177 → **15,179**, js-conformance 1,152/1,158 and dom-conformance 678/678 unchanged, 461 engine suites, 0 lost.

~~**Still open:** the `%`-slot half of this row (a script reading `el['%classList']`), which is a different mechanism~~ **Done in Phase 657** ([phase](docs/phases/657-task-18-still-open-is-closed.md), [finding](docs/findings/657-task-18-still-open-was-already-fixed.md)): the code fix is Phase 609 — `JsObject::slots` (`unordered_map<string, JsValue>`) now holds DOM slots (`%classList`, `%dataset`, etc.), class/super bookkeeping (`%home`, `%privates`, `%field_keys`) and `Array.prototype`'s `%ObjProto_toString%`; `DomBindings::slot`/`set_slot`/`clear_slot` and all `"%home"` uses in `JsEval.cpp`/`BuiltinsArray.cpp`/`DomHtmlBindings.cpp` use the cell map with `trace`/`release` support, `is_hidden_key`/`hidden_key` no longer hide `"%"` so `m["%x"]` enumerates via `Object.keys`/`JSON.stringify`/`for...in`/`Object.assign`/spread, `el["%classList"]=5` no longer changes `el.classList`, and `method["%home"]=evil` no longer changes `super` (`make test` 633/633 in 609, 656/656 here, `build/litebird` DOM/super checks pass).

## Files

`src/js/JsOps.cpp` (`JsIntrinsics::add_global`, `find_global`, the global object's enumeration), `src/js/BuiltinsObject.cpp`

## Described in

`tests/suites/285-aggregate-error.cpp` (the probe), `docs/phases/285-an-error-that-collects.md` §4

## Note

No write-up yet; the four globals that are own properties show what the shape should be
