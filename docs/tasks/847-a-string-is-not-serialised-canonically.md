# A string is not serialised canonically

**A string is not serialised canonically** since Phase 847 ([phase](docs/phases/847-a-declaration-list-parsed-and-serialised.md),
[finding](docs/findings/847-what-a-declaration-list-parses-to.md)): the declaration-list
differential found this engine keeping the source text of a string where both references
serialize it, or drop the declaration it broke. Phase 961
([phase](docs/phases/961-content-string-serialization.md)) closed the rows a string-only
`content` value had; the rest stayed open.

Phase 1122 ([phase](docs/phases/1122-a-string-is-serialised-canonically.md),
[finding](docs/findings/1122-the-source-text-that-was-kept.md)) closes them. A raw newline
inside a string drops that declaration and every one after it, while the ones before it
stand; an EOF-closed string keeps its trailing whitespace; `quotes` decodes its escapes and
double-quotes them; a `grid-template-areas` cell is read with its escapes decoded; a `url()`
scans escape-aware and is written inside `url("…")` on every property, `cursor` included;
and a `font-family` or `font` family string is the name it spells — bare when the name is an
identifier, canonical double-quoted when it is not. Mixed `content` values, custom
properties and `var()` contents were probed and already keep their source as both
references do. The declaration-list lane the differential grades is exact: 0 disagreements
where Phase 961 left 110.

**Still open:** where the two references disagree nothing is graded — jsdom writes a
quoted family with spaces without its quotes and spaces `font`'s slash differently from
Chromium, and the suite holds Chromium's answer. This is not a full CSS Syntax tokenizer:
the rules are the ones the probes and the differential asked for and no more. The layout
and rendering paths were not changed.

## Files

`src/css/CssParser.cpp` (the `cursor` address scan, the url-safe decode),
`src/js/DomStyleBindings.cpp` (the serialiser, `parse_declarations`, the family rule),
`include/litebird/css/CssText.hpp`, `include/litebird/css/GridGrammar.hpp`

## Described in

CSS Syntax 3 §4.3.4 (consume a string token), §4.2 (identifiers), CSSOM §6.2 (serialise a
string), CSS UI 4 §5.7 (`cursor`), `docs/findings/847-what-a-declaration-list-parses-to.md`
(cause 2)

## Note

Phase 814 already has a row for `quotes` being echoed as written (its cause 5, closed by
Phase 818 for the computed value); this is the same defect one layer down, where it is not
a serialisation of a computed value but of the declaration itself.
