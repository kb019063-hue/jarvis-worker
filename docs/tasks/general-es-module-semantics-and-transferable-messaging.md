# General ES-module semantics and transferable messaging remain open.

**General ES-module semantics and transferable messaging remain open.** Phase 66 gives module workers a MIME-checked static graph subset (default/named/namespace imports; simple declaration/default/named exports; named and namespace re-exports) and gives Worker/Window/same-agent `MessagePort` neutral graph packets for primitives, ordinary objects and arrays — Phase 605 widens the packet to everything `structuredClone` clones (`Map`, `Set`, `RegExp`, `Date`, `Error`, `DOMException`, `ArrayBuffer`, the typed arrays and `DataView`, a view over the one cloned buffer). Named imports and `export *` are live, Phase 575 adds `export * as ns from` as one live namespace binding, and Phase 583 adds per-module `import.meta` with its resolved URL.

**Phase 624 links cyclic static graphs before evaluation:** export names (including `export *`) reach a fixed point, modules get stable namespaces and live getters before their bodies run, and depth-first evaluation runs each module once while preserving hoisted functions and lexical TDZ. `module_worker_cycles_link_before_evaluation_and_run_once` covers live imports, star and namespace re-exports through a cycle, function hoisting, TDZ, and per-module evaluation counts. Still unsupported: dynamic `import()`, top-level `await`, module `<script>` support, transferable ownership handoff, transferred/cross-agent ports, and `messageerror`; functions, symbols, DOM/host/exotic values and non-empty transfer lists reject with `DataCloneError`.

**`export * from './mod.js'` done in Phase 105 / finding 111** (`docs/phases/105-export-star-a-module.md`): the star is recorded in `ModuleTransform::star_exports`, the source module's namespace is republished beneath the module's own names, `default` is not republished and a nearer declaration wins. A namespace property is now an enumerable getter that resolves when it is read, not a copy made when the wrapper finished. Phase 416 ([`docs/phases/416-a-modules-exports-were-copies-of-its-bindings.md`](docs/phases/416-a-modules-exports-were-copies-of-its-bindings.md), finding 416) made the namespace getters live over the *binding* instead of over a snapshot: the wrapper published each export as `Object.defineProperty(exports, name, {get: function(){ return local; }})`, a getter closed over the module's own scope, and now returns its exports instead of leaving them on a global (the global kept every module the worker evaluated alive — 39,201 cells alive against 1,626). `import * as ns` and `export *` therefore answer 1, 2.

**Named imports are live since Phase 559** ([`docs/phases/559-live-named-module-imports.md`](docs/phases/559-live-named-module-imports.md), finding 559): the import environment now resolves names through accessors to the dependency's live namespace, preserving strict module execution, immutable imports and `undefined` `this` for a bare imported-function call; the regression changes the old `import { n, bump }` result from 1, 1 to 1, 2.

**Phase 575** ([`docs/phases/575-module-namespace-reexports.md`](docs/phases/575-module-namespace-reexports.md), [finding 575](docs/findings/575-module-namespace-reexports-were-refused.md)) adds `export * as ns from`: the transformer represents it as a generated namespace import plus an exported binding, so the dependency namespace (including `default`) remains one object through further named re-exports. `module_namespace_reexports_are_live` checks identity, live values, namespace keys, and immutable imports.

**Phase 583** ([`docs/phases/583-module-import-meta.md`](docs/phases/583-module-import-meta.md), [finding 583](docs/findings/583-module-workers-had-no-import-meta.md)) gives each module a stable, null-prototype `import.meta` object with a writable, enumerable, configurable `url` set to the resolved module URL. `module_worker_import_meta_is_per_module_and_stable` checks identity within and across modules, URLs, and descriptors; the core object semantics match Node v22.22.3 without requiring host-specific extra fields. Still open: dynamic `import()`, top-level `await`, and module `<script>` support; transferable messaging gaps above remain open too

## Files

`src/js/Worker.cpp`, `src/js/JsOps.cpp`, `src/js/DomWindowBindings.cpp`, `src/js/DomBindings.cpp`

## Described in

Phase 66 / finding 72 (`docs/phases/66-es-module-workers-and-structured-clone.md`, `docs/findings/72-es-module-workers-and-structured-clone.md`)

## Note

Phase 66 also makes the process-wide symbol/interface registries process-lifetime allocations, retaining Phase 40’s exit-order safety while removing their static-destructor race
