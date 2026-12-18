# Noncallable Symbol.toPrimitive hooks throw since Phase 519

**Noncallable Symbol.toPrimitive hooks throw since Phase 519** ([phase](docs/phases/519-noncallable-to-primitive.md), [finding](docs/findings/519-noncallable-to-primitive-fell-back.md)): the shared ToPrimitive helper treated every noncallable exotic hook as absent. It now implements GetMethod's nullish-versus-noncallable distinction immediately after its single lookup, throwing TypeError before ordinary fallback can read valueOf or toString.

## Files

`src/js/JsOps.cpp`, `tests/suites/519-noncallable-to-primitive.cpp`

## Described in

Phase 518's remaining GetMethod gap; test262 isFinite/isNaN noncallable-hook cases

## Note

Closed at this dispatch site: 223 focused checks match Node v22.22.3; 157 fail on the baseline. Same-base test262 conversion directories improve 2,596 → 2,600/2,725 and default helper-regression directories 15,236 → 15,240/15,686, eight distinct gains and zero lost. Other GetMethod sites, Symbol-preserving ToPropertyKey and built-in-specific fast paths remain separate.

## Struck in Phase 1201

`make verify-done-rows` asks this row's question of the engine — `THROW TypeError` — and that is Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1201-rows-that-were-done.md), [finding](../findings/1201-rows-that-were-done.md)).
