# Phase 944 — escapes decode before the name is looked up

**Finding:** [`docs/findings/944-an-escape-was-not-decoded.md`](../findings/944-an-escape-was-not-decoded.md)

Phase 847's declaration-list differential found 124 answers behind one
tokeniser rule: `\63 olor: red` is the declaration `color: red` to jsdom 31
and Chromium 158 (CSS Syntax 3 §4.3.8 decodes an identifier's escapes as it
consumes it) and nothing to this engine — the name was nobody's property —
`color: \72 ed` was `color: red` to them and nothing here, and so was
`COLOR: \52 ed`. The row (21 of the table) asked for the decode in both
declaration tokenisers, with an inventory — a property name in a `style`
attribute, a value, a custom property, a selector in a rule, a declaration
written by `setProperty` — and the note that the lane measures the first two
while the others want a probe each before they are claimed. This phase ran
those probes first and fixed every site where the references decode.

## What changed

- `css_consume_escape` and `css_decode_escapes`
  (`include/litebird/css/CssText.hpp`) are the one decoder: §4.3.8's escape
  (hex up to six digits and the one whitespace that may end them, a newline
  after the backslash denoting nothing, 0 and surrogates U+FFFD) and a pass
  over text that decodes every escape outside a quoted string, a string
  keeping its source.
- `parse_declarations` (`src/js/DomStyleBindings.cpp`) decodes the property
  name before `is_custom_property` and the canonicalisation — `--\78 ` is
  `--x` — and the value after the literal-`!important` test, which is the
  raw `!`'s to make (an escaped `\21` is an identifier, not the bang
  keyword), and before the empty-value rule. A `style` attribute, an
  attribute set from script, a `cssText` write and a rule block all parse
  here, so all four decode.
- `CssParser::parse_declaration` (`src/css/CssParser.cpp`) reads the
  property name escape-aware: the whitespace that ends `\63` is consumed as
  part of the escape, not read as the space that ends the name, so `\63 olor`
  reaches the lower-case transform as `color`. The value is decoded after
  the important test; stylesheet rules, `@font-face` and `@keyframes`
  declarations parse here.
- `set_value` (`src/js/DomStyleBindings.cpp`) decodes the value a script
  hands a setter — `setProperty('color', '\72 ed')` sets `red`, as both
  references do — while whether the argument is blank stays the raw text's
  own answer, and the property **name** a script hands `setProperty` or
  `removeProperty` is not decoded at all: both references refuse
  `\63 olor` as written (probed), so the engine's untouched
  `property_argument` is the agreed answer.
- One value is deliberately not decoded: a **grid** property's. GridGrammar
  (`include/litebird/css/GridGrammar.hpp`) parses it from the source with
  its escapes intact, which is how `\31st` (the ident `1st`, valid) and
  `1st` (a number and an ident, invalid) stay distinguishable — WPT's
  `grid-area-valid.html` takes the first and `grid-area-invalid.html`
  refuses the second, and the first CI run of this pull request lost five
  subtests to flattening them into one string before `is_grid_property`
  (declared in `CssParser.hpp`) gated the decode in all three sites.

## The probes

The row's inventory was measured against jsdom 31.0.0 and Chromium 158.0.0
before anything was claimed (8 December 2026): a `style` attribute's escaped
name and value, `COLOR: \52 ed`, a custom property `--\78 : 7px` with
`var(--x)` resolving to `7px`, a stylesheet rule's name and value, a
`cssText` write, an attribute set from script and a `setProperty` value all
decode in both references; a `setProperty` name, a `removeProperty` name are
refused as written by both; a selector's escape (`.f\6f o` matching `.foo`)
already worked in all three implementations. The first, second, fourth,
seventh, eighth, ninth and tenth are fixed here; the refusals need no work;
the selector needed none.

## The suite

`tests/suites/944-an-escape-in-a-property-name-or-a-value-is-not-decoded.cpp`
pins the whole inventory: the three measured style-attribute texts through
`cssText`, `length`, the declared value, the computed value and the
attribute (which keeps the source), the custom property with `var()`
resolving, the string boundary (`content: "\22 x"` keeps its source — the
serialisation row owns the rest), both stylesheet rules, a `cssText` write,
`setProperty`'s value decoding and its name not, `removeProperty`'s name
not, `setAttribute`'s style decoding, and the grid boundary — `\31st` sets
and reads back `\31 st`, the literal `1st` is refused.

## Checks

```
make test    895 suites (this suite the new one)
make diff-declarations    200 cases, 5,937 graded answers, 257 disagreements (was 381)
make diff-declarations-mutation    199 perturbed, 199 moved, every one reported
make diff-rules    200 disagreements (unchanged)
make diff-computed    13 disagreements (unchanged)
make diff-style-api    25 disagreements (unchanged)
make wpt    9,570 of 9,824 subtests, 254 listed failures, 0 unlisted (floor 9,570)
python3 tools/ci/check_docs.py    0 failures
python3 tools/ci/check_suites.py    ok, 505 files of their own
python3 tools/ci/check_numbers.py    the README row rewritten to 257
```

## Still open

The token-level split of a declaration list still finds the first literal
`:`, so a name that spells a colon out of a literal one (`x\: y`) would
split at the escaped colon — no reference measurement asks for it. A string
keeps its source and is not re-serialised: that is cause 2 of finding 847,
57 ledger answers, another row. The other causes of finding 847 (vendor
prefixes, functions left open, `calc()` order, …) are their own rows too.
