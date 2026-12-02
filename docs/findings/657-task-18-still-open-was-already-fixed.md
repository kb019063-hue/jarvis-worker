# Finding 657: the Still open of task 18 was already fixed

## Summary

Task 18 ("A built-in global is an own property of the global object since Phase 404") fixed `Object.getOwnPropertyNames(globalThis)` from 5 → 78 names, but left open "the `%`-slot half of this row (a script reading `el['%classList']`), which is a different mechanism". The same `%`-slot mechanism was the audit finding "A script can read and write the engine's own slots" — DOM and class/super slots stored as hidden `"%"+name` properties, forgeable as `el['%classList']=5` and `method['%home']=evil`, and `m["%x"]` invisible to enumeration.

Phase 609 already fixed that mechanism on `main` (`JsObject::slots`, `is_hidden_key` change, `tests/suites/609-engine-slots-are-not-properties.cpp`). The task file and table were the only thing still open.

## Root cause

Bookkeeping lag: the code fix (609) closed the audit row and landed, but the task that named the same mechanism as its Still open was not updated in that pull request, so its file and `AGENTS.md` row stayed open while `main` already contained the fix.

## Fix

No engine change. `docs/tasks/a-built-in-global-is-an-own-property-of-the-global-object.md` now strikes the Still open as **Done in Phase 609** (linking phase 609 and finding 609), and `AGENTS.md` strikes the task's row as **Done in Phase 657**.

## Verification

`python3 tools/ci/check_docs.py` 0 failures; `make test` 656/656; `python3 tools/tasks.py 18` shows Done in Phase 609.

## Remaining scope

Task 18 is now fully closed. The `%`-slot code remains covered by 609's suite.
