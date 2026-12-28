# Phase 645 — the `MappedArguments` environment cycle is already collected

Task: row 19 of the Open tasks table, "`MappedArguments` retains its enclosing
`JsEnvironment` via a strong `shared_ptr` (`m_env`), leaking sloppy direct-`eval`
scopes" (found in Phase 586). Finding 645.

## 1. What the row said

A sloppy, non-method function that calls direct `eval` gets `uses_arguments`, and
its `arguments` object is a `MappedArguments` holding `m_env`, a
`std::shared_ptr<JsEnvironment>`. The environment holds the `arguments` binding,
so the cycle environment → binding → object → `MappedArguments` → environment is
closed. The row said the cycle leaked +523 cells per call, and its note said the
586 suite worked around it with `is_method` until `MappedArguments` took part in
GC tracing or stopped holding a strong reference.

## 2. What is true on `main` `c619a9d`

- `MappedArguments::trace` is the GC's hook for the object. When the collector
  counts (`heap.counting()`) and the object has one shared owner, it counts its
  environment edge (`count_environment(m_env)`). Its owner's reference is then
  internal, so the collector can find the whole cycle unreachable. The count first
  appears in the history in the merge `c619a9d` (#609). I did not trace the commit
  inside it.
- The 586 suite no longer has an `is_method` wrapper for its eval helpers. The
  workaround the row's note describes is gone.
- Measured with a probe linked against `build/` (`alive_cells` after a collection,
  growth from 500 calls to 2000): no growth for eight shapes. Those are
  `eval` with nothing kept; `arguments` read and dropped; `arguments` in an object
  literal; a closure that returns `arguments`; a function made by a function; an
  `eval` that declares a variable. The one shape that grows is the one that
  retains the last `arguments` object (constant, 1 cell).

So the leak the row describes does not occur on `main`. The condition in the
row's note is met.

## 3. What this phase adds

- `tests/suites/645-mapped-arguments-environment.cpp`. Each shape runs 500 and then
  2000 times, and the surviving cells must not grow with the calls. The shapes that
  keep nothing must stay exactly constant. The shape that keeps the last object
  must hold exactly one.
- **Checked against a regression.** With `MappedArguments::trace` changed to return
  before counting the environment (a temporary mutation of `src/js/JsEval.cpp`,
  reverted afterwards), the suite fails at `long_run - short_run == 0`. So the
  suite sees the leak, and the restored source passes it.
- `tests/suites/602-mapped-arguments-gc.cpp` already runs an eval churn at its end,
  but it only prints residue to stderr when the count grows, and asserts nothing.
  This suite is the first assertion on the same behaviour. 602 is left as it is.
- The row is struck in AGENTS.md, and its task file says it is done.

No engine code changed.

## 4. Verification

- `make suite SUITE=tests/suites/645-…`: passes on the restored source; fails on
  the mutant.
- `make test`: 667 of 667 suites pass, this one included.
- Isolated sanitizer run of this suite (`make asan-suite SUITE=…`): see the pull
  request.
- Not run: `make asan` and `make deep` (CI's).

## 5. What is still open

Nothing in this row. The 586 phase document keeps its own description of the
cycle, which was accurate when written; this phase records that it no longer
holds.
