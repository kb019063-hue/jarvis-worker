# The `@supports` property list is kept by hand

**Found in Phase 922** ([phase](docs/phases/922-css-supports-reads-the-engines-own-answers.md),
[finding](docs/findings/922-css-supports-was-not-asking-the-parser.md)), and
half fixed there.

Phase 922 made `CSS.supports` ask `CssParser::supports_condition`, the evaluator
`@supports` uses, so the two surfaces answer alike. That turned the property
lists into the load-bearing part, and they did not agree with each other or with
what the engine keeps. Twice over, and both measured:

- `supports_declaration`'s `supported_props` had 143 names and was missing 28 of
  the 147 declarations `StyleResolver::apply_longhand` reads (`background-clip`,
  `text-indent`, `grid-auto-columns`, `grid`, `grid-template`, `caption-side`,
  `direction`, the four `-webkit-` flex aliases, …). `make wpt` fell to
  9497/9824, 73 unlisted failures in five `css/css-grid/parsing/` files gated on
  `CSS.supports`, until that list was brought up to the cascade's 147 (175
  names with the aliases and the shorthands).
- The style object's table — `known_properties()` in
  `src/js/DomStyleBindings.cpp`, **308** names — is what the declaration API
  keeps, and CSS Conditional Rules 3's "Definition of support" asks about
exactly that. At the first
  head of #922 the answer was false of **81 of the 148** declarations the
  landing session measured through `style.setProperty`, including `writing-mode:
  vertical-rl`, `aspect-ratio: 16 / 9`, `display: flow-root`, `object-fit: cover`
  and `clip-path: circle(5px)`. The table moved to `src/css/CssParser.cpp` as
  `css_property_is_known()`, read by `dom::is_css_property` and by
  `supports_declaration`, which now says yes if **either** list has the name.

**Still open.**

- **Two lists, and each is hand-kept, and they drift.** 312 names in the style
  object's (308 when the row was written: `main` added `mask-image` and
  `mask-repeat` in the two days after, and a copy of the table in
  `CssParser.cpp` was a day stale when `main` was merged on 10 December — suite
  1005 caught it), 175 in
  the cascade's, 8 in one and not the other (`-webkit-background-clip` and the
  four `-webkit-` flex names are cascade-side; `-moz-appearance` and the
  `-webkit-` text ones are style-side). A phase that teaches `apply_longhand` a
  property teaches neither list, and the drift is silent until a page features a
  rule it has — the suite pins the agreement over 61 pairs, and no pair is a
  property nobody has written yet. One source of truth, something a
  `StyleResolver` can answer and `supports_declaration` can read, is the fix.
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

`src/css/CssParser.cpp` (`supports_declaration`, `supported_props`,
`css_property_is_known`), `src/css/StyleResolver.cpp` (`apply_longhand`),
`src/js/DomStyleBindings.cpp` (`is_css_property`)

## Described in

CSSOM §3.2, CSS Conditional Rules 3 §3 and §3.1, its "Definition of support",
`docs/findings/922-css-supports-was-not-asking-the-parser.md`
