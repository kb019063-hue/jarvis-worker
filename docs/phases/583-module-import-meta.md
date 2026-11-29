# Phase 583: `import.meta` in module workers

## What was wrong

The module-worker source transformer rejected `import.meta`. A module therefore could not learn its own resolved URL or pass its per-module metadata object to another function.

## What changed

The transform now rewrites each unescaped `import.meta` meta-property, including occurrences inside functions, to a collision-free generated binding. One object is created per evaluated module with a null prototype and a writable, enumerable, configurable `url` data property set to that module's resolved URL. All occurrences within the module use the same object; dependencies get their own objects. Dynamic `import()` remains unsupported.

The regression compares entry and dependency URLs, stable identity within each module, distinct identity between modules, prototype and property descriptors, mutation, and extensibility. The core identity, prototype, URL descriptor, mutation, and extensibility expectations were checked against Node v22.22.3. Node adds host-specific `import.meta` fields (for example, `dirname` and `filename`), so the regression requires the specified `url` property without treating a host's optional extra fields as universal.

## Verification

Validation passed: `make build/test_suite -j2`; the focused Phase 583 suite; `make test` (all 613 engine suites and 114 cross-origin checks); `python3 tools/ci/check_docs.py`; and `git diff --check`. A separate Node v22.22.3 check confirmed the shared object semantics and descriptor values; optional Node host fields are intentionally not required.

## What remains open

Cycles, dynamic `import()`, top-level `await`, module `<script>` support, and the other module-record and transferable-messaging gaps remain outside this phase.
