# Finding 1490 — the serial reset in every realm, so two realms minted one brand

**Finding 1490, Phase 1490.** The private-name serial in
`JsInterpreter::define_class` (`src/js/JsEval.cpp`) came from
`m_next_private_id`, a `uint64_t` member starting at 0 in each interpreter.
A class evaluation's private names are stored under `"\x01<serial>:<name>"`,
and the brand check (`JsValue::get_private`, `has_private`) is slot presence
under that key. Per-interpreter serials are unique only within one
interpreter: the first class realm 1 evaluated and the first class realm 2
evaluated both minted serial 1, so their `#m` were the same slot, both
realms' instances carried both classes' private methods, and
`c1.access(c2)` returned the method's value where PrivateBrandCheck owes a
TypeError. The same-realm multiples-evaluations tests passed throughout,
because within one interpreter the serials do differ — which masked the
defect everywhere except across realms (test262's `$262.createRealm()`, and
in pages, an iframe's window against its parent's).

The fix makes the counter process-wide: `static inline
std::atomic<uint64_t> m_next_private_id{0}` in
`include/litebird/js/JsInterpreter.hpp`, the same pattern the class already
uses for `s_registry_lock`. The minting expression needed no change, no
stored key changes meaning (serials only ever grow; a key minted before the
change is never re-minted after it), and `src/js/JsEval.cpp` — in use by an
open pull request — is untouched.

Measured on base `9ce18dc` at the pinned test262 commit: the ten
`private-*-multiple-evaluations-of-class-realm` tests gained, none lost in
the graded set (15,629 → 15,639 of 15,686), and
`tests/suites/1490-private-brand-is-not-shared-between-realms.cpp` holds the
method, getter and same-realm shapes. No other path depended on the reset:
serials are write-only identities, compared for equality nowhere else.
