# Mapped places lose their value on a partial redefine

A sloppy simple function's `arguments` is a mapped exotic: each place and
its parameter are one binding seen twice. Redefining a place *partially* —
attributes only, no value — must keep the binding and its value. Here the
mapping survives for `delete` and for the parameter, but the place itself
reads `undefined` afterwards:

```
function f(a) {
    Object.defineProperty(arguments, "0", { configurable: false });
    return [delete arguments[0], a, arguments[0]].join(',');
}
f(1)   // Node v22.22.3: "false,1,1"; here: "false,1,"
```

Measured 8 December 2026 by Phase 938, `main` at `3b6e1d5` (identical
before and after that phase: the phase changed the `callee` shape, not the
exotic). Fourteen `language/arguments-object/mapped/*` cases fail on it
(`mapped-arguments-nonconfigurable-*`, `nonconfigurable-nonwritable-*`):
after the redefine the descriptor and the read disagree with the parameter
(`0 descriptor value should be 2; 0 value should be 2`). A `{value: 5}`
redefine is not this defect — it keeps the mapping here as in Node (row
47's note) — and neither is anything about `callee`.

**Status:** Done in Phase 950 ([phase](../phases/950-mapped-arguments-partial-redefine.md), [finding](../findings/950-mapped-arguments-partial-redefine.md), PR #950). `MappedArguments::remove` now checks `frozen`/`sealed` and `PropertyMap::Configurable` before clearing `m_names[index]` (§10.4.4.5), `define_parsed_descriptor` and `descriptor_for` query `exotic->host_value` so partial redefines and dense descriptors never read stale elements or the `undefined` placeholder (§10.4.4.1–§10.4.4.2), `MappedArguments::defining` preserves prior attribute flags, `Object.seal`/`Object.freeze` validate before punching holes and snapshot/unmap frozen mapped indices (§7.3.15), and `make_arguments_object` maps only passed arguments and only the final occurrence of duplicate parameter names (§10.4.4.7). Verified on test262 `language/arguments-object` (`243 → 257` of `263`, `+14` gained, `0` lost; all 43 `mapped/*` cases pass) and Node v22.22.3 differential probes.

## Files

`src/js/JsValue.cpp` (the `MappedArguments` exotic hooks and the
define-own-property path that consults them), `src/js/JsEval.cpp`
(`make_arguments_object`, which installs the exotic), a suite of its own.

## Described in

ECMA-262 §10.4.4.2 (`[[DefineOwnProperty]]` of mapped arguments);
`language/arguments-object/mapped/*`; found beside
[Phase 938](docs/phases/938-strict-arguments-callee-poison.md).

## Note

Redefine at two granularities: attributes-only (mapping and value both
stay) and value-carrying (value updates through the mapping). Not beside a
row that changes `src/js/JsValue.cpp` or the arguments half of
`src/js/JsEval.cpp`.
