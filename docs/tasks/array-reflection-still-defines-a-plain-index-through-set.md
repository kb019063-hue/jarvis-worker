# Array reflection still defines a plain index through Set.

**Array reflection still defines a plain index through Set.** Phase 617 found that `Reflect.defineProperty` on an array hole can invoke an inherited setter and fail to create an own property; the plain-attributes shortcut also accepts configurable:true on a sealed dense index. Growing beyond readonly length throws even with Reflect's false-returning mode. JSON now bypasses this path, but direct Object/Reflect definitions still need one validated own-index implementation.

## Files

`src/js/BuiltinsObject.cpp` (`define_parsed_descriptor` array-index shortcut)

## Described in

Phase 617 / finding 617; [`docs/phases/617-json-reviver-defines-data-properties.md`](docs/phases/617-json-reviver-defines-data-properties.md)

## Note

Open. Node yields `true,0,true,99`, `false,1`, `false`; the saved base and fixed engine yield `true,1,false,7`, `true,99`, and TypeError. Preserve partial descriptor defaults and Object-versus-Reflect rejection behavior.
