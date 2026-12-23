# A vendor-prefixed property is stored, and its value never checked

**A vendor-prefixed property is stored, and its value never checked** since Phase 814 ([phase](docs/phases/814-a-style-declarations-api.md),
[finding](docs/findings/814-what-a-style-declaration-does.md)): Phase 814 built the
declaration-API differential — one script of operations on `element.style`, run by this engine, by
jsdom 31.0.0's cssstyle and by Chromium 158.0.0, graded only where the two references agree — and
this is one of the four causes it found behind the 69 answers both references refuse.

**Done in Phase 962 and closed by the review of
[Phase 962](../phases/962-a-vendor-prefixed-property-is-routed-and-checked.md)
([finding](../findings/962-what-a-vendor-prefix-names.md)).** The alias table was measured
name by name against both references: a prefixed name is admitted only where it names a
property this engine has, routed to its base where one exists and the value checked as that
base property's grammar (`-webkit-box-shadow: 7px` fails exactly as `box-shadow: 7px` does,
the check below), or refused like an unknown property (`-moz-appearance` and its like are
gone from the guard and their camel accessors are the expando both references make). Four
names — `-webkit-text-fill-color`, `-webkit-box-orient`, `-webkit-line-clamp`,
`-webkit-tap-highlight-color` — are properties of their own and keep their prefix with their
own grammars. Four rows this measurement found sit under this one: a shadow's written text,
`transition`'s fifth longhand, the computed value of a `-webkit-` property of its own, and the
base transform/transition/animation grammars.

`setProperty('-moz-appearance', '7px')` and `setProperty('-webkit-box-shadow', '7px')` both
leave a declaration behind here — and the second serialises as `box-shadow: 7px;` — where both
references refuse the property entirely (value `''`, `length` 0). `setProperty` guards a write
with `is_css_property(name)` (`src/js/DomStyleBindings.cpp:5510`), and that list holds the
`-moz-`/`-ms-` aliases because `el.style.MozAppearance` and its like are real accessors a page
uses; so a prefixed name gets past the guard, and the value then goes into the map without ever
being checked against the property the alias stands for. 18 answers of Phase 814's differential.

**Still open:** nothing of this row. The four rows this measurement found sit under it: a
shadow's written text (`docs/tasks/962-a-shadows-value-keeps-its-written-text.md`),
`transition`'s fifth longhand
(`docs/tasks/962-a-transition-sets-four-longhands-not-five.md`), the computed value of a
`-webkit-` property of its own
(`docs/tasks/962-a-computed-webkit-property-value-is-not-mapped.md`), and the base
transform/transition/animation grammars
(`docs/tasks/962-a-transition-animation-or-transform-value-is-stored.md`).

## Files

`src/js/DomStyleBindings.cpp` (`is_css_property()`, the alias list, `setProperty`)

## Described in

CSSOM §6.6.1, CSS Compatibility 1 (vendor-prefixed names are not CSS properties),
`docs/findings/814-what-a-style-declaration-does.md` (cause 2)

## Note

The engine already knows `box-shadow`'s grammar — `-webkit-box-shadow: 7px` failing the
same way `box-shadow: 7px` does would be the check that the alias is routed rather than stored.
