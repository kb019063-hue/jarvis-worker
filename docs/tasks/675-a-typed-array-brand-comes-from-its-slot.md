# A typed array's brand is its internal slot, not a tag on a prototype, since Phase 675

**A typed array's brand is its internal slot, not a tag on a prototype, since Phase 675** ([phase](docs/phases/675-a-typed-array-brand-comes-from-its-slot.md), [finding](docs/findings/675-the-brand-that-was-a-tag-on-a-prototype.md)): §23.2.3.38 puts one accessor on `%TypedArray%.prototype` whose getter is TypedArrayName(this), and §20.1.3.6 brands a view with the same slot. The engine wrote a writable, enumerable data property on each of the nine constructor prototypes instead, so the tag was the brand: `Object.prototype.toString.call(Uint8Array.prototype)` named a prototype as a view, `Object.create(Uint8Array.prototype)` did too, a view's brand could be written over, and a subclass's view answered its prototype's name rather than its own. The accessor is installed, the per-constructor data properties are gone, and `object_tag` asks `js_typed_array_name` — the same `element_name` table the accessor reads — after any tag along the chain, so a script that replaces the accessor with a plain value still names the view, as Node v22.22.3 does.

## Files

`src/js/TypedArray.cpp` (the accessor in `install_typed_array_prototype`, `js_typed_array_name`), `src/js/BuiltinsObject.cpp` (`object_tag`), `include/litebird/js/TypedArray.hpp`

## Described in

ECMA-262 §23.2.3.38, §20.1.3.6 (steps 15–16), §7.3.22

## Note

15 checks in `tests/suites/675-a-typed-array-brand-comes-from-its-slot.cpp`, Node v22.22.3 alike on all 15. test262 `built-ins/TypedArray` **697/1,453 → 709/1,453 (+12)**, with `Symbol.toStringTag` **3/18 → 15/18** and `TypedArrayConstructors/prototype/Symbol.toStringTag` **0/2 → 1/2**, measured on one tree with the change stashed and then applied; `built-ins/Object`, `built-ins/Function` and `language/statements/class` unchanged; `make test` **697/697** and **114/114**, js-conformance **1,153/1,158** and DOM **678/678**. **Still open:** the tag is still the string key `"@@toStringTag"` rather than a symbol (row 39's problem) — `get [Symbol.toStringTag]` is only what the getter is *named* — and BigInt typed arrays plus the `$262` passthrough cases are the rest of that directory. **Read before changing:** two orders were wrong here before they were right. The getter must be named `get [Symbol.toStringTag]` (test262's `built-in-function-object` compares the source text), and the slot must be asked *after* any tag found along the chain, not before, because a plain value a script installs on `%TypedArray%.prototype` names the view in Node.
