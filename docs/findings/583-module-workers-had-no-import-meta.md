# Finding 583: Module workers had no `import.meta`

## What was wrong

`WorkerModuleLoader` rejected the `import.meta` meta-property, so a module could not inspect its own URL and repeated `import.meta` reads had no object identity to preserve.

## What changed

The module source transform rewrites `import.meta` to a collision-free generated binding. The loader installs one null-prototype object per module with a writable, enumerable, configurable `url` property containing the resolved module URL. Reads from functions in that module retain the same object; another module gets a distinct object. Dynamic `import()` remains refused.

## Verification

`module_worker_import_meta_is_per_module_and_stable` passes in `tests/suites/583-module-import-meta.cpp`. The suite checks the entry and dependency URLs, per-module identity, cross-module separation, the `url` property descriptor, null prototype, extensibility, and mutability. `make test` passed all 613 engine suites and 114 cross-origin checks; `python3 tools/ci/check_docs.py` and `git diff --check` passed. A separate Node v22.22.3 check confirmed the shared object semantics; its host-specific extra `import.meta` fields are deliberately not treated as required.

## What remains open

Cycles, dynamic `import()`, top-level `await`, module `<script>` support, and other module-record and transferable-messaging gaps remain open.
