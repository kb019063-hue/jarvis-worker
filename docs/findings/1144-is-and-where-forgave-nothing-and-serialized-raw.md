# 1144. `:is()` and `:where()` rejected invalid items as strict selector lists and serialized dropped branches raw

Reproducing Row 162 (`docs/tasks/1116-is-and-where-do-not-forgive.md`) against
Chromium `158` and `jsdom 31` showed four gaps across `SelectorParser`,
`CssParser::parse_simple_selector()`, and `serialize_selector_attribute_values()`:

1. **Strict list parsing for `:is()` and `:where()`**:
   `SelectorParser::parse_pseudo()` parsed `:is(...)` and `:where(...)` with the
   same strict `parse_list()` path used by `:not()`, `:has()`, and `:matches()`,
   so any non-selector item (`:bogus`, `div:has()`, nested `:has()` inside
   `:has()`, `p >`, empty items, or unbalanced extra tokens isolated inside a
   comma branch) caused the outer selector to fail `SelectorList::parse()` and
   `CssParser::parse_rule()` instead of dropping only the invalid branch.
2. **Incomplete pseudo-element tracking across functional pseudo-classes**:
   `SelectorParser` only carried `pseudo_element` on the subject compound for
   generated pseudo-elements (`::before`/`::after`/`::backdrop`) and ignored
   `::first-line`, `::first-letter`, `::selection`, `::part()`, `::slotted()`,
   `:first-line`, and `:first-letter`. Selectors 4 §3.2 forbids pseudo-elements
   inside all functional pseudo-classes: Chromium `158` and `jsdom 31` drop any
   pseudo-element branch inside forgiving `:is()`/`:where()` (including
   `:is(::backdrop)`) and reject the selector outright in `:not()`, `:has()`,
   `:host()`, and `:host-context()`. Meanwhile `:nth-[last-]child(... of ...)`
   did not receive `in_has` from enclosing `:has()`.
3. **`CssParser::parse_simple_selector()` delimiter and empty-list handling**:
   The `(...)` scanner only tracked parenthesis depth and strings, turned
   comments inside `:is(...)` into spaces (`div/**/.k` vs `div/**/p`), and marked
   empty `compact_arg` invalid even for `:is()` / `:where()`.
4. **Raw `selectorText` output**:
   `serialize_selector_attribute_values()` only rewrote attribute operators and
   values, leaving dropped branches, extra commas/spaces, unspaced combinators,
   and mixed-case `:IS(` / `:WHERE(` untouched in `CSSStyleRule.selectorText`.

Phase 1144 adds `<forgiving-selector-list>` splitting and parsing
(`split_forgiving_item()` / `parse_forgiving_list()`) for `:is()` and
`:where()`, tracks `Compound::has_pseudo_element` across all compounds and
pseudo-elements, propagates `in_has` into `:nth-[last-]child(... of ...)`,
adds full `()`/`[]`/`{}`/escape/bad-string/comment handling in
`CssParser::parse_simple_selector()`, updates `serialize_selector_attribute_values()`
to serialize canonicalized surviving `:is()`/`:where()` branches with sheet
`@namespace` context, and updates suite `776` for empty `:is(::backdrop)` /
`:where(::backdrop)`. See [Phase 1144](../phases/1144-is-and-where-forgive.md).
