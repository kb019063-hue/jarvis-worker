# A vendor-prefixed property is stored, and its value never checked

**A vendor-prefixed property is stored, and its value never checked** since Phase 814 ([phase](docs/phases/814-a-style-declarations-api.md),
[finding](docs/findings/814-what-a-style-declaration-does.md)): Phase 814 built the
declaration-API differential — one script of operations on `element.style`, run by this engine, by
jsdom 31.0.0's cssstyle and by Chromium 158.0.0, graded only where the two references agree — and
this is one of the four causes it found behind the 69 answers both references refuse. Nothing is
fixed yet.

`setProperty('-moz-appearance', '7px')` and `setProperty('-webkit-box-shadow', '7px')` both
leave a declaration behind here — and the second serialises as `box-shadow: 7px;` — where both
references refuse the property entirely (value `''`, `length` 0). `setProperty` guards a write
with `is_css_property(name)` (`src/js/DomStyleBindings.cpp:5510`), and that list holds the
`-moz-`/`-ms-` aliases because `el.style.MozAppearance` and its like are real accessors a page
uses; so a prefixed name gets past the guard, and the value then goes into the map without ever
being checked against the property the alias stands for. 18 answers of Phase 814's differential.

**Still open:** The aliasing at the guard: a prefixed name should be admitted only where it names a
property this engine has (so `-webkit-box-shadow` is `box-shadow` and takes `box-shadow`'s
grammar, and `-moz-appearance` is either `appearance` or nothing), and the value should be
checked as that property's. Which aliases are real is a table to write down, one row per
prefix, from what the two references accept.

## Files

`src/js/DomStyleBindings.cpp` (`is_css_property()`, the alias list, `setProperty`)

## Described in

CSSOM §6.6.1, CSS Compatibility 1 (vendor-prefixed names are not CSS properties),
`docs/findings/814-what-a-style-declaration-does.md` (cause 2)

## Note

The engine already knows `box-shadow`'s grammar — `-webkit-box-shadow: 7px` failing the
same way `box-shadow: 7px` does would be the check that the alias is routed rather than stored.
