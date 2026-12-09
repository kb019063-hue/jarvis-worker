# A `calc()` in a declaration was echoed as written, and `1q` was a tenth of its size

Phase 932's finding. The declaration echo kept a `calc()`, `min()`, `max()` and
`clamp()` as written, where jsdom 31.0.0 and Chromium 158.0 both write a folded,
sorted form (`calc(10px - 2em)` reads `calc(-2em + 10px)`). Behind it, `absolute_factor`
gave `q` as 96 / 25.4 / 10, so `1q` was a tenth of its length.

**Origin, as `git log -S` shows it.** The keep-as-written branch in
`normalize_length` came from `5b2657c5` (13 November 2026). The `q` factor came from
`e3d1c737` (17 November 2026), which has no phase number.

**What changed.** A folding canonicaliser (`canonicalize_calc_folded`,
`include/litebird/css/Calc.hpp`) is used by `normalize_length` for the echo; the `q`
factor is 96 / 25.4 / 4. The phase write-up is
[Phase 932](../phases/932-a-calc-in-a-declaration-is-echoed-in-canonical-form.md).

**Still open.** The exponent forms, `min(1px, 2em, 3px)` (the references disagree),
`calc(min(10px, 2em) * 2)` (the references write `calc(2 * min(10px, 2em))`), and the
full unit order. They are listed in
[the task](../tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md).
