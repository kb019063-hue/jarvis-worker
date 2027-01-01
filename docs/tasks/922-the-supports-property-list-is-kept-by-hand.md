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
- **The value is no longer a table of the query's own** (10 December). The CSS
  layer hands the question to the style layer's `Block::set`, the path a rule's
  declaration takes, so `CSS.supports('width', 'nonsense')`,
  `('grid-template-rows', 'repeat(2, nonsense)')`, `(font: 12px)` and
  `(border: 1px 1px)` are false. What that exposed is the other half: **for 106
  names the engine keeps, the style object has no grammar and takes any value**,
  so `style.setProperty('accent-color', 'nonsense')` keeps the declaration here
  and Chromium 158 drops it, and the query says true with the engine. The names
  are:

  `-webkit-transform` `accent-color` `all` `animation-delay`
  `animation-direction` `animation-duration` `animation-fill-mode`
  `animation-iteration-count` `animation-play-state`
  `animation-timing-function` `backdrop-filter` `backface-visibility`
  `background` `background-blend-mode` `background-image`
  `background-position` `background-position-x` `background-position-y`
  `background-size` `block-size` `border-image` `border-image-outset`
  `border-image-repeat` `border-image-slice` `border-image-source`
  `border-image-width` `break-after` `break-before` `break-inside` `clip`
  `column-fill` `column-rule` `column-rule-color` `column-rule-style`
  `column-span` `columns` `container-type` `content-visibility` `fill`
  `fill-opacity` `font-feature-settings` `font-kerning` `font-size-adjust`
  `font-stretch` `font-variant` `font-variant-caps` `font-variant-numeric`
  `gap` `grid-column-gap` `grid-gap` `grid-row-gap` `inline-size` `inset`
  `inset-block` `inset-inline` `justify-self` `line-break` `list-style-image`
  `mask-image` `max-block-size` `max-inline-size` `min-block-size`
  `min-inline-size` `object-position` `orphans` `overflow` `overflow-anchor`
  `overscroll-behavior` `page-break-after` `page-break-before`
  `page-break-inside` `perspective-origin` `place-content` `place-items`
  `place-self` `rotate` `scale` `scroll-margin` `scroll-padding`
  `scroll-snap-align` `scroll-snap-type` `scrollbar-width` `shape-outside`
  `stroke` `stroke-dasharray` `stroke-dashoffset` `stroke-linecap`
  `stroke-linejoin` `stroke-opacity` `tab-size` `text-align-last`
  `text-decoration-style` `text-overflow` `text-shadow`
  `text-underline-position` `transform` `transform-box` `transform-origin`
  `transform-style` `transition-delay` `transition-duration`
  `transition-timing-function` `translate` `widows` `word-wrap` `zoom`

  Teaching them grammars is a phase of its own: it changes
  what the style object keeps, and the review's page is the oracle for it.
- **Two shorthands the engine answers two ways.** `(background: red red)` and
  `(transition: 1s 1s 1s)` are refused by the style attribute's grammar
  (`inline_shorthands()`) and taken by the rule's (`shorthands()`), so the two
  paths of `Block::set` disagree — the one place the engine still answers one
  declaration two ways, and the row that closes it is a shorthand grammar's.
  Since the fourth review (11 December) the query asks the table a rule's own
  style reads its declarations through (`inline_mode` true), which is the
  attribute's; the sheet and the rule agree with it.
- **System colours are the other direction** and are on row 714: a system-colour
  keyword `@supports` accepts and `StyleResolver` drops.

## Files

`src/css/CssParser.cpp` (`supports_declaration`, `supports_props`,
`css_property_is_known`, `install_css_declaration_validator`),
`src/css/StyleResolver.cpp` (`apply_longhand`), `src/js/DomStyleBindings.cpp`
(`is_css_property`, `Block::set`, `declaration_is_accepted`, `property_rules`)

## Described in

CSSOM §3.2, CSS Conditional Rules 3 §3 and §3.1, its "Definition of support",
`docs/findings/922-css-supports-was-not-asking-the-parser.md`
