# `text-rendering` and `quotes` are echoed as written, not serialised — **done in Phase 818**

**`text-rendering` and `quotes` are echoed as written** since Phase 806
([phase](docs/phases/806-a-computed-style-differential.md),
[finding](docs/findings/806-what-three-implementations-answer.md)): Phase 806
built a computed-style differential — one page of declarations read back by this
engine, by jsdom 31.0.0's cssstyle and by Chromium 158.0.0, graded only where
the two references agree — and this was one of the eight causes behind the 193
answers both references refuse. It was cause 5, twelve answers, and Phase 818
closed it
([phase 818](docs/phases/818-two-keywords-are-serialised-not-echoed.md),
[finding 818](docs/findings/818-a-computed-style-was-the-text-the-page-wrote.md)).

Canonicalisation for these two kinds of value where every other kind has it — a
keyword list and a string. `text-rendering: geometricPrecision` read back
`geometricPrecision` where both references read `geometricprecision`, and
`quotes: '«' '»'` read back with single quotes where both write `"«" "»"`. CSSOM
§6.2 serialises a keyword in its canonical (lower-case) form and a string with
`"` and an escape, the way `JSON.stringify` writes one. Neither property had a
rule in `property_rules()`, so both fell to `ValueKind::Any` — the text as
written.

**Done:** `text-rendering` has `ValueKind::Keyword` and its four SVG 2 §11.3
keywords in the parser's table, so a fifth is refused; `quotes` has
`normalize_quotes`, which takes `none` or an even number of strings and writes
them out with `"`. The differential went from 193 disagreements to 181 with no
other answer moving, and the twelve ledger lines were deleted.

**Still open, and not this row:** the inventory of which properties the engine
still echoes is a larger question than these two, and `src/js/DomStyleBindings.cpp`
answers it for one property at a time. The other seven causes of finding 806 are
rows of their own.

## Files

`src/js/DomStyleBindings.cpp` (`normalize_value()`, `property_rules()`,
`normalize_quotes`), `src/css/CssParser.cpp` (`css_keyword_value_is_valid`),
`tests/computed/ledger.txt`

## Described in

CSSOM §6.2, SVG 2 §11.3, CSS 2 §12.2,
`docs/findings/806-what-three-implementations-answer.md` (cause 5),
`docs/findings/818-a-computed-style-was-the-text-the-page-wrote.md`

## Note

The differential asks `text-rendering` and `quotes` only where a generated case
happens to declare them (ten and two readings). A property that the lane does
not name is not measured at all, so the count of 193 was never the whole of what
the engine echoes — it is the whole of what this lane asks about.
