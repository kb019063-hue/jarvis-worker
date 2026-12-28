# A private name minted in another realm is the same slot

**A private name's slot key carries a serial minted per class evaluation, and
the counter started at 0 in every interpreter** (`m_next_private_id` in
`include/litebird/js/JsInterpreter.hpp`, consumed in
`JsInterpreter::define_class`, `src/js/JsEval.cpp`). The first class a realm
evaluates takes serial 1 there as everywhere, so realm 2's `#m` and realm 1's
`#m` are the same key (`"\x011:#m"`) — and an instance of realm 2's class
carries realm 1's private slots. The brand check then waves it through:
`c1.access(c2)` runs c1's private method instead of throwing the TypeError
PrivateBrandCheck requires.

Ten test262 tests measured it, 27 December 2026 at the pinned commit
`2e58f87d8350` (graded set 15,629 of 15,686 before): the
`private-*-multiple-evaluations-of-class-realm` family in
`language/expressions/class` — methods, getters, setters, static fields and
static accessors, each in both realms' directions. Within one realm the
serials differed, which is why the same-realm versions of these tests always
passed.

Fixed in Phase 1490: the counter is one process-wide
`static inline std::atomic<uint64_t>`, so no realm, frame or worker re-mints
another's serial. The graded set gained the ten tests and lost none
(15,629 → 15,639). [phase](../phases/1490-private-brand-is-not-shared-between-realms.md),
[finding](../findings/1490-the-serial-reset-in-every-realm-so-two-realms-minted-one-brand.md).

## Files

`include/litebird/js/JsInterpreter.hpp` (the counter's declaration),
`tests/suites/1490-private-brand-is-not-shared-between-realms.cpp`.

## Described in

ECMA-262 §15.7.14 (ClassDefinitionEvaluation: each evaluation's private names
are fresh) and PrivateBrandCheck; test262
`language/expressions/class/private-*-multiple-evaluations-of-class-realm*`
at the pinned commit.

**Struck in the table.** The row is struck through in `AGENTS.md` on 28 December
2026 (#1562), when the file had room under its budget again: nothing is left. Phase 1490 made the private-name serial one process-wide
counter, and the ten realm cases the file names pass.
