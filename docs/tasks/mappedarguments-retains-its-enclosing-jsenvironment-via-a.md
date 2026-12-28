# `MappedArguments` retains its enclosing `JsEnvironment` via a strong `shared_ptr` (`m_env`), leaking sloppy direct-`eval` scopes

**Done in Phase 645** ([`docs/phases/645-mapped-arguments-environment.md`](docs/phases/645-mapped-arguments-environment.md), finding 645): the cycle is collected on `main`; `MappedArguments::trace` counts its environment edge. A regression suite pins it.

**`MappedArguments` retains its enclosing `JsEnvironment` via a strong `shared_ptr` (`m_env`), leaking sloppy direct-`eval` scopes** (found in Phase 586): `JsParser.cpp` sets `uses_arguments = true` on any non-method sloppy function containing a syntactic `eval(...)` call; creating `MappedArguments` captures `m_env` via `std::shared_ptr<JsEnvironment>`, forming an uncollectable `JsEnvironment -> arguments JsObject -> MappedArguments -> m_env` cycle (+523 cells per call observed in `tests/test_suite.cpp` `automatic_gc_reclaims_churn_without_calling_gc`).

## Files

`src/js/JsEval.cpp` (`MappedArguments`), `src/js/JsParser.cpp` (`uses_arguments`), `src/js/Heap.cpp`

## Described in

[Phase 586](docs/phases/586-assignment-reference-semantics.md), [finding 586](docs/findings/586-assignment-reference-semantics.md)

## Note

`tests/suites/586-assignment-reference-semantics.cpp` wraps direct-`eval` test helpers in concise object methods (`is_method`) so `automatic_gc` stays flat until `MappedArguments` participates in GC tracing or avoids strong `m_env` cycles
