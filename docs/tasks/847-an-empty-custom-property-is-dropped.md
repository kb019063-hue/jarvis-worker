# An empty custom property is dropped

**Done in Phase 888** ([phase](docs/phases/888-an-empty-custom-property-is-a-value.md),
[finding](docs/findings/888-an-empty-value-is-not-no-value.md)).

`style="--x: "` was `--x: ;` — a custom property whose value is the empty token
sequence — to both references, and nothing here: CSS Variables 1 §2 allows any token
sequence as a custom property's value, including none. Twenty answers of Phase 847's
declaration differential (cause 7), and the same text written through `cssText` or
held by a sheet's rule dropped the same way, because two gates checked the value
before they read the name: `parse_declarations::finish` pushed only non-empty
values, and `normalize_value` answered false to an empty value above the
custom-property branch. A custom property now passes both; every other property
still meets the empty check where it did. The serialisation writes `--x: ;` with the
space, `getPropertyValue` reads `''` (jsdom's raw answer there is a single space,
which the lane's line-stripping makes read alike — recorded in the phase), and
`setProperty('--x', '')` still removes, as CSSOM §6.2.1 says.

## Files

`src/css/CssParser.cpp` (the parse half, which was already right — the row's
original suspect), `src/js/DomStyleBindings.cpp` (`parse_declarations::finish`,
`normalize_value`)

## Described in

CSS Variables 1 §2 (custom properties), CSSOM §6.2 (serialisation),
`docs/findings/847-what-a-declaration-list-parses-to.md` (cause 7),
`docs/findings/888-an-empty-value-is-not-no-value.md`

## Note

`--x:7px;--y:8px` (no spaces) and `--X: 7px` (an upper-case name, which is a
different property) both agreed before and keep agreeing; the suite pins them as
controls. `@supports (--x: )` still answers false — no lane grades it, so it was
left alone — and the rest of cause 7 is the escape, vendor-prefix, shorthand,
`!important` and `calc()`-order rows elsewhere on the board.
