# Phase 657: the Still open of task 18 is closed

The task "A built-in global is an own property of the global object since Phase 404" was fixed for its main part by Phase 404 (5 → 78 names, `own_keys_hook`/`own_property_hook`), but kept a **Still open** note:

> the `%`-slot half of this row (a script reading `el['%classList']`), which is a different mechanism

That half was the same mechanism as the audit row "A script can read and write the engine's own slots" — DOM slots (`%classList`, `%dataset`, …) and class/super bookkeeping (`%home`, `%privates`, `%field_keys`, `%ObjProto_toString%`, `%svgViewBox`) lived as hidden `"%"+name` properties, `is_hidden_key` hid every `"%"` key, so `el['%classList']=5` forged `el.classList` and `method['%home']=evil` forged `super`, and `m["%x"]` was invisible to `Object.keys`/`JSON.stringify`.

Phase 609 already moved those slots off the property table (`JsObject::slots`, `DomBindings::slot`/`set_slot`/`clear_slot`, `JsEval.cpp` `%home` → `slots["home"]`, `is_hidden_key` no longer hides `"%"`), verified by `tests/suites/609-engine-slots-are-not-properties.cpp` (`make test` 633/633). The code is therefore already on `main`.

What was still open was the bookkeeping: `docs/tasks/a-built-in-global-is-an-own-property-of-the-global-object.md` still listed the `%`-slot half as Still open, and `AGENTS.md` still listed the task as open. This phase closes it: the task file now strikes that line as **Done in Phase 609** (with the Phase 609 links and verification), and `AGENTS.md` now strikes the task's row as **Done in Phase 657**, the pull request that carries the bookkeeping.

## Files

`docs/tasks/a-built-in-global-is-an-own-property-of-the-global-object.md`, `AGENTS.md`

## Verification

- `python3 tools/ci/check_docs.py` 0 failures; `AGENTS.md` has the rows and lines of `origin/main` plus its own row.
- `make test` 656/656 (no new suite; 609's suite already covers `el['%classList']=5`, `m["%x"]` enumeration, `super` not forgeable).
- Task 18 now reads as closed; `python3 tools/tasks.py 18` shows the struck Still open as Done in Phase 609.
