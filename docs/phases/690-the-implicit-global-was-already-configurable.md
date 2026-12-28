# Phase 690 — the implicit global was already configurable

**Finding:** [`docs/findings/690-the-implicit-global-was-already-configurable.md`](../findings/690-the-implicit-global-was-already-configurable.md)

Row 36 of "Open tasks" (text in [`docs/tasks/the-global-objects-delete-agrees-with-its-own.md`](../tasks/the-global-objects-delete-agrees-with-its-own.md))
still listed a sloppy implicit global as `configurable: false`, blocked on
#421. #421 has landed. This phase checked the clause against the engine and
against Node v22.22.3, and found it already true.

## What changed

Only the row's text: its "Still open" clause is now recorded as closed, with
the evidence. No source or suite changed.

## Checks

```
tests/suites/431-global-configurable.cpp   asserts true,true,true and a successful delete for zzImplicit
probe (engine vs Node v22.22.3)            identical for implicit globals at top level, in a function,
                                           through globalThis, their delete, and a declared var
python3 tools/ci/check_docs.py             0 failures
python3 tools/ci/check_numbers.py          0 failures
python3 tools/ci/check_rows.py             ok
```
