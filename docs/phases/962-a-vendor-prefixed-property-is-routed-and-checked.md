# Phase 962: a vendor-prefixed property is routed to its base and its value is checked, and the review of the row

**Task:** [docs/tasks/814-a-vendor-prefix-gets-past-the-guard.md](../tasks/814-a-vendor-prefix-gets-past-the-guard.md)
**Finding:** [docs/findings/962-what-a-vendor-prefix-names.md](../findings/962-what-a-vendor-prefix-names.md)
**Suite:** `tests/suites/962-a-vendor-prefixed-property-is-routed-and-checked.cpp`

Phase 814's declaration-API differential found 69 answers this engine gave
that both references refuse, over four causes. This is cause 2's full review:
a vendor-prefixed name got past `is_css_property` because the alias list held
names no reference accepts (`-moz-appearance`, `-moz-user-select`,
`-webkit-overflow-scrolling`), real aliases were kept prefixed instead of
routed (`-webkit-user-select`, `-webkit-text-size-adjust`, the four
`-webkit-border-*-radius` corners), and the value of a routed write was never
checked against the grammar of the property it named — so
`setProperty('-webkit-box-shadow', '7px')` left `box-shadow: 7px;` behind.

## What the references answer

The alias table was measured name by name against jsdom 31.0.0 and Chromium
158.0 (the finding holds the whole table). Three shapes:

1. **Routed to a base** — the value is the base property's and is checked as
   its grammar; `cssText` writes the base name. `-webkit-box-shadow`,
   `-webkit-border-radius`, the four corner radii, `-webkit-transform`, the
   `-webkit-transition` and `-webkit-animation` families, `-webkit-appearance`,
   `-webkit-user-select`, `-webkit-text-size-adjust`.
2. **A property of its own, prefix kept** — `-webkit-text-fill-color`
   (a colour), `-webkit-box-orient` (`horizontal | vertical | inline-axis |
   block-axis`), `-webkit-line-clamp` (`none | <integer ≥ 1>`),
   `-webkit-tap-highlight-color` (a colour; jsdom refuses the name entirely,
   so only the refusals both give are gradeable).
3. **Not a property at all** — every value of `-moz-appearance`,
   `-moz-user-select`, `-moz-box-shadow`, `-moz-border-radius`, `-ms-flex`,
   `-ms-transform`, `-webkit-overflow-scrolling`, `-webkit-margin-collapse`
   and the `-webkit-border-{top,left,bottom,right}-radius` side shorthands is
   refused by both. `el.style.MozAppearance = 'none'` is an expando in both
   references: it reads back `none` and serialises nothing.

`box-shadow`'s grammar, as both references take it: `none`, or `<shadow>#` —
per shadow two to four lengths in x, y, blur, spread order, one colour and
one `inset`, in any order. One length (`box-shadow: 7px`), a percentage, five
lengths, two colours, two `inset`s and a negative blur are refused; a negative
offset or spread is taken.

## What the engine did, and what changed

`src/js/DomStyleBindings.cpp`:

- `canonical_css_property` gains the six routes that were missing
  (the four corner radii, `-webkit-user-select`, `-webkit-text-size-adjust`),
  and its comment states the split between the aliases and the four names
  that are properties of their own. The base `text-size-adjust` joins
  `known_properties()` — the route dead-ended at the guard without it.
- `known_properties()` drops `-moz-appearance`, `-moz-user-select` and
  `-webkit-overflow-scrolling`: refused like unknown names now, camel
  accessor and all (the expando is what both references do).
- `normalize_value` checks `box-shadow` (`normalize_box_shadow`, the
  `<shadow>#` above, the value kept as written), `text-size-adjust`
  (`auto | none | <percentage>`) and `-webkit-line-clamp`
  (`none | <integer ≥ 1>`); `property_rules()` gives
  `-webkit-text-fill-color` and `-webkit-tap-highlight-color` the colour
  grammar and `-webkit-box-orient` the keyword grammar, whose four keywords
  live in the shared checker in `src/css/CssParser.cpp` like every other
  keyword-only property's.

So `setProperty('-webkit-box-shadow', '7px')` fails exactly as
`setProperty('box-shadow', '7px')` does — the row's regression check — and
the two spellings of every routed alias behave alike from one code path.

## Verification

`tests/suites/962-a-vendor-prefixed-property-is-routed-and-checked.cpp` pins
the admission table (every refused name and value), the routing (the base
name in `cssText`, both spellings reading one shadow, the computed base), the
grammars of the four properties of their own, and the row's check — all
values measured in both references first, only fields they agree on. What
they disagree on is listed at the end of the suite.

## What is left

Four rows this review found and did not take (each under this row in the
table): a shadow's written text where both references write a canonical
shadow; `transition`'s fifth longhand `transition-behavior`; the computed
value of a `-webkit-` property of its own; and a transition, animation or
transform value of the base spelling that both references refuse and this
still stores. The last of these is the same defect as Phase 814's cause 1
against three grammars that cause's review never reached.

## Described in

CSSOM §6.6.1, CSS Compatibility 1 (vendor-prefixed names), CSS Backgrounds 3
§7.2 (`box-shadow`), CSS Text 4 §7.2 (`text-size-adjust`), CSS Flexbox §3.1.1
(`-webkit-box-orient`), `docs/findings/962-what-a-vendor-prefix-names.md`
