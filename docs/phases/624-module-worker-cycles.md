# Phase 624: Cyclic module-worker graphs

## What was wrong

The module-worker loader discovered a dependency only while evaluating its importer. Encountering a module already being evaluated was treated as an error, and a module namespace was created only after its body completed. That made a static cycle impossible to link: an importing module had no stable namespace or live bindings for the back-edge.

## What changed

The loader now discovers each module record and its resolved dependencies before running module bodies. It computes export names to a fixed point across `export *` edges, allocates stable module namespace objects and import environments for the whole graph, and then instantiates each module before evaluation. Instantiation advances a generated module generator only to a suspension point: function declarations and live export getters exist, lexical bindings remain in their temporal dead zones, and no module body has run yet.

Evaluation then follows static dependencies depth-first. A back-edge returns the already linked namespace, while each module body transitions through evaluation once. The implementation preserves live named imports, namespace imports, named re-exports, `export *`, and namespace re-exports through cyclic graphs. Dynamic `import()`, top-level `await`, module `<script>` support, and transfer-list ownership handoff remain outside this phase.

## Regression and verification

`module_worker_cycles_link_before_evaluation_and_run_once` builds two mutually dependent modules. It checks live values through named imports, `export *`, and a namespace re-export; confirms that an exported function is available during dependency evaluation; verifies that a lexical import read before initialization throws `ReferenceError`; and proves each module body runs once.

Validation passed: `make build/test_suite -j2`; the focused Phase 624 suite; `make test` (all 647 engine suites and 114 cross-origin checks); `python3 tools/ci/check_suites.py`; and `git diff --check`.

## What remains open

Dynamic `import()`, top-level `await`, module `<script>` support, transferable ownership handoff, transferred/cross-agent ports, and `messageerror` remain unsupported. Existing limitations of the static import/export grammar and star-export ambiguity resolution are unchanged.
