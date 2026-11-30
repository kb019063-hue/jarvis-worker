# A keyword CSS property checks its grammar since Phase 235

**A keyword CSS property checks its grammar since Phase 235** ([`docs/phases/235-a-keyword-with-no-grammar.md`](docs/phases/235-a-keyword-with-no-grammar.md), [finding 239](docs/findings/239-a-keyword-property-was-free-text.md)): a property with no rule in `property_rules()` was free text — `setProperty('cursor','pointy')` stored it and `getPropertyValue`, `cssText` and `getComputedStyle` all handed it back, where a browser drops the declaration. Thirty-five keyword properties now have a `ValueKind::Keyword` rule (`table-layout`, `writing-mode`, `mix-blend-mode`, `object-fit`, `white-space`, `cursor`, `list-style-type`, `justify-content`, `align-items`, `will-change` and the rest), `font-weight` is keywords *or* a number so `700` still passes, and an invalid value is refused at the door.

**Done in Phase 244** ([`docs/phases/244-a-function-is-a-grammar-too.md`](docs/phases/244-a-function-is-a-grammar-too.md), [finding 248](docs/findings/248-a-function-value-was-free-text.md)): each of the four has its function grammar — `none | strict | content | [ size || inline-size || layout || style || paint ]` for `contain`, `none | <filter-function>+` for `filter` (blur/hue-rotate/the `<number-percentage>` family/`drop-shadow`/`url(…)`), a comma-separated layer list with a required `<mask-reference>` for `mask`, and `none | url(…) | [ <basic-shape> || <geometry-box> ]` with validated shape arguments for `clip-path`; `will-change` is no longer a keyword rule but takes a comma-separated list of custom idents, so `will-change: transform, opacity` is kept.

**Still open:** a `<style>` sheet's declarations are checked by the cascade rather than by this table.

## Files

`src/js/DomStyleBindings.cpp`, `tests/suites/235-css-keyword-values.cpp`

## Described in

[`docs/phases/235-a-keyword-with-no-grammar.md`](docs/phases/235-a-keyword-with-no-grammar.md), [`docs/findings/239-a-keyword-property-was-free-text.md`](docs/findings/239-a-keyword-property-was-free-text.md); CSS Values 4, CSS Display, CSS Text

## Note

The suite sets one keyword CSS allows and one value nothing allows for each of 35 properties, and asserts `font-weight: 700` survives
