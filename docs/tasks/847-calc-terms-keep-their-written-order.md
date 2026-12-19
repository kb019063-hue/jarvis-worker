# `calc()` terms keep the order they were written

**`calc()` terms keep the order they were written** since Phase 847 ([phase](docs/phases/847-a-declaration-list-parsed-and-serialised.md),
[finding](docs/findings/847-what-a-declaration-list-parses-to.md)): Phase 847 built the
declaration-list differential — the text a `style` attribute holds, read back as `cssText`, `length`,
the attribute, the declared value and the computed value by this engine, by jsdom 31.0.0's cssstyle
and by Chromium 158.0.0, graded only where the two references agree — and this is one of the six new
causes behind the 498 answers both references refuse. Nothing was left to fix: the canonicaliser
was already in the tree (Phases 932 and 1142), so this row is struck without an engine change.

`width: calc(10px + 2em)` serialises as `calc(2em + 10px)` in jsdom 31 and in Chromium 158
and as written here. CSS Values 4 §10.1: the terms of a sum are serialised in a canonical order —
numbers before dimensions, then by unit — which is what makes two equal `calc()` expressions the same
text and therefore comparable. Eighteen answers of Phase 847's differential, and the declaration keeps
the source text rather than a computed value, which is the same shape as its string and escape
causes.

**Mended in Phase 932** ([phase](docs/phases/932-a-calc-value-is-folded.md),
[finding](docs/findings/932-a-calc-value-is-folded.md)): a `calc()` is folded and its terms sorted
where a length normaliser sees it, so `width: calc(10px + 2em)` reads back `calc(2em + 10px)`.
Measured again in Phase 1211 before anything was changed: 43 readings on `main` `9cdd652` agree with
Chromium 158 to the character, `margin-top: calc(2em + 10px)` among them.

**The door one further in, mended in Phase 1211**
([phase](../phases/1211-a-math-function-inside-a-value-is-folded-wherever-it-stands.md),
[finding](../findings/1211-the-math-function-was-folded-only-where-a-length-was-meant.md), suite
`tests/suites/1211-a-math-function-inside-a-value-is-folded-wherever-it-stands.cpp`): the fold was
the typed normalisers' only, so a grid track list, `translate`, `rotate`, `border-spacing`,
`border-image-width`/`-outset` and the logical sizes handed their math functions back as written —
19 of 52 readings of the page `cd` differed from the browser. `Block::store` now folds every
`calc()`/`min()`/`max()`/`clamp()` a value holds, innermost first, and keeps the text where the
folder refuses it (`cd`: mended 10, LOST 0; `ce`, the guards: mended 2, LOST 0).

**The row is done; its title is struck in Phase 1219** ([phase](../phases/1219-calc-terms-already-canonical.md), [finding](../findings/1219-calc-terms-already-canonical.md)): `AGENTS.md` on `main` had since fallen to 79,332 / 80,000, so the strike passes `check_docs.py`; the row's move to `docs/tasks-done.md` remains the landing session's.

**The third door, mended in Phase 1237**
([phase](../phases/1237-a-calc-that-makes-an-integer.md),
[finding](../findings/1237-the-integer-slot-refused-the-whole-declaration.md), suite
`tests/suites/1237-a-calc-that-makes-an-integer.cpp`): an `<integer>` property —
`z-index`, `order`, `column-count` — refused a math function outright, so
`z-index: calc(1 + 2)` was *no declaration* (`""`, computed `auto`) where
Chromium 158 keeps `calc(3)` and computes `3`. `ValueKind::Integer` now takes one,
the computed value is the integer it makes rounded half up and clamped
(`z-index` at 2147483647, `column-count` at one column), and the resolver reads
the same number into the style it lays out with. 41 readings over four pages:
34 differed on `main`, 0 with it.

**Still open:** a value model rather than a stored string for `calc()`; a call whose whole value is
a number (`scale: calc(1 + 0.5)`, `calc(1.5)` in the browser, refused by the folder here); and the
second component Chromium fills into a one-component position or size (`background-position: 10px`
is `10px center` there), which is a fill and not a fold. Phase 1237 leaves two more: the number
Chromium prints to seven digits above 2^31 (`calc(2.14748e+09)`), and `orphans`/`widows`, which
have no grammar entry here at all, so a `calc()` in them is still unfolded.

## Files

`src/css/CssParser.cpp`, `src/js/DomStyleBindings.cpp` (`canonicalize_css_value()`)

## Described in

CSS Values 4 §10.1 (serialising a calculation), CSSOM §6.2,
`docs/findings/847-what-a-declaration-list-parses-to.md` (cause 8)

## Note

Phase 790 recorded `calc()` answered as text for any `-width` property; this is the narrower
half of it — the value *is* a `calc()`, and it is written back in the order the page wrote it.

## Struck in Phase 1219

`make suite SUITE=a_calc_in_a_declaration_is_echoed_in_canonical_form` and `make suite SUITE=a_calc_sum_writes_its_products_as_parenthesized_terms` both pass; `getPropertyValue('width')` for `calc(10px + 2em)` returns `calc(2em + 10px)` and `cssText` returns `width: calc(2em + 10px);`. The canonicaliser landed at Phases 932 and 1142, so the row of `AGENTS.md` is struck through ([phase](../phases/1219-calc-terms-already-canonical.md), [finding](../findings/1219-calc-terms-already-canonical.md)).
