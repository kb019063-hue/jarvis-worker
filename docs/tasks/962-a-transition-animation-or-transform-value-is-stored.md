# A transition, animation or transform value is stored where both references refuse it

**A transition, animation or transform value is stored where both references refuse it** since
Phase 962 ([phase](docs/phases/962-a-vendor-prefixed-property-is-routed-and-checked.md),
[finding](docs/findings/962-what-a-vendor-prefix-names.md)): the vendor-prefix alias table
routes `-webkit-transform`, the `-webkit-transition` family and the `-webkit-animation` family
to their base names, so a bad value must fail the same way for either spelling — and measuring
"the same way" showed the base spellings accept values both references refuse.

`setProperty('transform', '7px')` leaves `transform: 7px;` here; jsdom 31.0.0 and Chromium
158.0 both refuse it (value `''`, `length` 0). The same `7px` is stored for `transition`
(which even expands it into four longhands), `animation`, `transition-delay`,
`transition-duration`, `transition-property`, `transition-timing-function` and
`animation-delay` — the whole family takes any token where each takes a `<time>`, a
`<transform-function>` list or its own grammar. Phase 837 closed the width, flex-shorthand and
text-decoration-line answers of Phase 814's cause 1 (a value the grammar does not take is
stored); these three grammars were never in that review's corpus, and the routed spellings
fail exactly as the base ones do, which is all the vendor-prefix row promised.

**Still open:** give `transform`, `transition` and `animation` (and their longhands) the
grammar check their values have — a `<transform-function>` list for `transform`, a
`<single-transition>` list for `transition`, a `<single-animation>` list for `animation`,
`<time>` for the delay and duration longhands — as Phase 837 gave `width` and
`text-decoration-line` theirs.

## Files

`src/js/DomStyleBindings.cpp` (`property_rules()`, `normalize_value`, the shorthand expansion)

## Described in

CSSOM §6.6.1 (a value that does not parse is not added), CSS Transforms 1 §3 (`<transform-list>`),
CSS Transitions 1 §2, CSS Animations 1 §3,
`docs/phases/962-a-vendor-prefixed-property-is-routed-and-checked.md`

## Note

`setProperty('transition', '7px')` is the smallest probe: both references answer `''` and
`length` 0. Suite `tests/suites/962-a-vendor-prefixed-property-is-routed-and-checked.cpp`
excludes these refusals and names this row; `make diff-style-api` is the differential that
counts the rest.
