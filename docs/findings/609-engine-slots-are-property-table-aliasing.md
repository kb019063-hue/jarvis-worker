# Finding 609: engine slots were string properties

## Summary

Internal slots — the DOM's `%classList` etc., and the class/super bookkeeping `%home`/`%privates`/`%field_keys` — were stored as ordinary properties with hidden flags (`"%"+name` in `PropertyMap`). `is_hidden_key` then hid every `"%"` key from enumeration. A script could therefore forge engine state by assigning `el["%classList"]=5` (making `el.classList` a number) or `method["%home"]=evil` (changing `super`), and its own `m["%x"]=1` was invisible to `Object.keys`/`JSON.stringify`.

## Root cause

Slots and script properties shared one namespace (`PropertyMap`). The engine added `"%"+name` entries with `Hidden` (writable|configurable, not enumerable) and filtered them from `own_keys` via `is_hidden_key`. That hid both the engine's entries and a script's `"%x"` property, and left the engine's entries reachable as `obj["%x"]`.

`%home` was the same: `ctor.define_property("%home", proto, Hidden)` and `fn.define_property("%home", target, Hidden)` put the home object in the property table; `callee.get_property("%home")` read it, so `method["%home"]=evil` replaced it.

## Fix

Add `JsObject::slots` (`unordered_map<string, JsValue>`) as a parallel map that is not a property. `DomBindings::slot`/`set_slot`/`clear_slot` and all `"%home"`/`"%field_keys"`/`"%privates"`/`"%ObjProto_toString%"` uses in `JsEval.cpp`/`BuiltinsArray.cpp`/`DomHtmlBindings.cpp` now read/write `cell->slots`. `Heap::trace` and `release_contents` handle the new map. `is_hidden_key`/`hidden_key` no longer hide `"%"`, so `m["%x"]` enumerates normally; `"@@"`/`"__x__"` stay hidden for the symbol/legacy rows.

## Regression coverage

`tests/suites/609-engine-slots-are-not-properties.cpp` fails on the prior tree (DOM slot forged, `"%x"` not in `JSON.stringify`/`Object.keys`, `hasOwnProperty("%home")` true before forging) and passes after. It also checks that `super` still works after forging and that private fields survive.

## Verification

- `make test` 633/633
- `build/litebird --run-js` DOM/super/private checks pass
- Node v22.22.3 agrees that `JSON.stringify({a:1,"%x":2})` is `{"a":1,"%x":2}` and `Object.keys` includes `"%x"`
- `python3 tools/ci/check_docs.py` / `check_suites.py` 0 failures

## Remaining scope

No further work in this finding. The `"@@"`/`"__x__"` hiding is intentional until `Symbol` becomes a real key type (row 44).
