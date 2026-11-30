# Finding 624: Module-worker cycles were rejected during recursive evaluation

## What was wrong

A static dependency edge back to a module already in the loader's `Evaluating` state raised an unsupported-cycle error. Since export namespaces were built only after evaluation, the module on the back-edge could not be linked to a stable namespace or expose its live bindings.

## What changed

Module workers now discover and link the complete static dependency graph before evaluating any body. Every record receives a stable namespace, exported names flow through `export *` edges to a fixed point, and generated module generators are advanced to a pre-body suspension point to create binding getters in their real lexical environments. A depth-first evaluation pass treats an `Evaluating` record as a graph back-edge and executes each body once.

## Verification

`module_worker_cycles_link_before_evaluation_and_run_once` checks two mutually dependent modules, named and star-export bindings, a namespace re-export, live mutation, function hoisting, a temporal-dead-zone `ReferenceError`, and one execution per module. `make test` passed all 647 engine suites and 114 cross-origin checks; the focused regression, `python3 tools/ci/check_suites.py`, and `git diff --check` passed.

## What remains open

Dynamic `import()`, top-level `await`, module `<script>` support, and transferable-messaging gaps remain open. The existing static subset's grammar and star-export ambiguity rules have not been expanded.
