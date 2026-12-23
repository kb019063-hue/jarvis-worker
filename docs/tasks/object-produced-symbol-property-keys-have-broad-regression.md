# Object-produced Symbol property keys have broad regression coverage in Phase 538

**Object-produced Symbol property keys have broad regression coverage in Phase 538** ([phase](docs/phases/538-symbol-property-key-conversion.md), [finding](docs/findings/538-object-symbol-key-was-stringified.md)): ToPropertyKey previously sent objects through ToString, which rejects a Symbol result. Phase 538 independently implemented the fix, but an equivalent implementation landed concurrently in #544. The main sync retains #544's code; #538's final diff adds only tests/docs, with no production change.

## Files

`tests/suites/538-symbol-property-key-conversion.cpp` (helper implementation retained from #544 in `src/js/JsOps.cpp`)

## Described in

Phase 519's remaining Symbol-preserving ToPropertyKey gap; test262 Object.hasOwn/prototype conversion cases

## Note

Closed at the shared helper: 309 checks across eighteen callers match Node v22.22.3; the baseline fails 92. Four additional indexed-access probes cover both interpreter and bytecode VM. Original pre-sync test262 comparison 15,253 → 15,264/15,686: 11 gained and zero lost, not an additional gain over #544. Internal string-backed Symbol keys and missing Symbol.prototype[Symbol.toPrimitive] remain separate.

## Struck in Phase 1225

`make verify-done-rows` asks this row's question of the engine — `1 1` — an object whose `toString` returns a Symbol becomes that Symbol key — and that is
Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1225-rows-done-again.md), [finding](../findings/1225-rows-done-again.md)).
