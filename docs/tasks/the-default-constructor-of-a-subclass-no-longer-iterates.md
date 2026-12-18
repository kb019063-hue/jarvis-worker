# The default constructor of a subclass no longer iterates its arguments

**The default constructor of a subclass no longer iterates its arguments** (Phase 160, `docs/findings/165-a-default-constructor-asked-an-iterator-it-never-had.md`). For a class with no constructor the parser writes `constructor(...args) { super(...args); }`, and since Phase 63 a spread asked the array for its iterator, so a script that replaced `Array.prototype[Symbol.iterator]` was called by `new Derived(1, 2)` — once for each default constructor on the way up — where the language hands the arguments on without iterating. `SpreadExpr` now carries a `synthesised` flag, set only where `parse_class` builds the implicit constructor, and `eval_arguments` copies the elements of a marked spread instead of calling `js_iterate`. The flag records where the spread came from rather than what it looks like: a fix keyed on the constructor's shape also silences a `constructor(...args) { super(...args); }` the *script* wrote, which must keep asking, and `tools/conformance/verify_default_constructor.py` fails on exactly that (`FAIL script-written super spread still asks`). Re-measured: `default-constructor-spread-override.js` fails on the previous binary with `Uncaught Error: @iterator invoked` and passes now; test262 two-binary 14856 → 14857 pass, 0 lost; js-conformance 1145/1158 against 1144/1158; `make test` 317/317

## Files

`include/litebird/js/JsParser.hpp`, `src/js/JsParser.cpp`, `src/js/JsEval.cpp`, `tools/conformance/verify_default_constructor.py`

## Described in

ARCHITECTURE.md, Phase 63, section 6; one failing case of `iteration.dat`; `docs/findings/165-a-default-constructor-asked-an-iterator-it-never-had.md`

## Note

Closed, not open. `src/js/JsEval.cpp` is the file several open rows share — a change here wants a test262 two-binary run, which is what caught nothing regressing

## Struck in Phase 1201

`make verify-done-rows` asks this row's question of the engine — `2 2` — and that is Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1201-rows-that-were-done.md), [finding](../findings/1201-rows-that-were-done.md)).
