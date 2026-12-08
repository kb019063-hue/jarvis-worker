# The `@supports` property list is kept by hand

**Found in Phase 922** ([phase](docs/phases/922-css-supports-reads-the-engines-own-answers.md),
[finding](docs/findings/922-css-supports-was-not-asking-the-parser.md)), and
half fixed there.

Phase 922 made `CSS.supports` ask `CssParser::supports_condition`, the evaluator
`@supports` uses, so the two surfaces answer alike. That turned the at-rule's
property list into the load-bearing part, and it was 28 names behind the
cascade: `supports_declaration`'s `supported_props` set had 143 names and was
missing 28 of the 147 declarations `StyleResolver::apply_longhand` reads, among
them `background-clip`, `text-indent`, `grid-auto-columns`, `grid`,
`grid-template`, `caption-side`, `table-layout`, `direction` and the four
`-webkit-` flex aliases. `make wpt` fell to 9497/9824 (73 unlisted failures, all
in five `css/css-grid/parsing/` files gated on `CSS.supports`) until the set was
brought up to the cascade.

**Still open.**

- **Nothing keeps the list true.** There are three lists of the engine's
  properties: this one (`src/css/CssParser.cpp`, `supported_props`),
  `known_properties()` in `src/js/DomStyleBindings.cpp`, and the branches of
  `StyleResolver::apply_longhand`. A phase that teaches the cascade a property
  does not teach either of the other two, and the drift is silent until a page
  features a rule it has. One source of truth — something a `StyleResolver` can
  answer and `supports_declaration` can read — is the fix.
- **A value is checked only where a keyword table names one.**
  `css_keyword_value_is_valid` has a table for some 40 properties; the rest
  accept any non-empty value. `CSS.supports('width', 'nonsense')` and
  `CSS.supports('grid-template-rows', 'repeat(2, nonsense)')` are true, and on
  `#a { width: nonsense } #b { width: 100px }` the cascade computes `a` 784px
  (`auto`) and `b` 100px — the value refused where the answer said yes. Answering
  a value means asking the same grammar `apply_longhand` parses, property by
  property.
- **System colours are the other direction** and are on row 714: a system-colour
  keyword `@supports` accepts and `StyleResolver` drops.

## Files

`src/css/CssParser.cpp` (`supports_declaration`, `supported_props`),
`src/css/StyleResolver.cpp` (`apply_longhand`),
`src/js/DomStyleBindings.cpp` (`known_properties`)

## Described in

CSSOM §3.2, CSS Conditional Rules 3 §3, §3.1,
`docs/findings/922-css-supports-was-not-asking-the-parser.md`
