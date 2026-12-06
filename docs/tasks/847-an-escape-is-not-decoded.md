# An escape in a property name or a value is not decoded

**An escape in a property name or a value is not decoded** since Phase 847 ([phase](docs/phases/847-a-declaration-list-parsed-and-serialised.md),
[finding](docs/findings/847-what-a-declaration-list-parses-to.md)): Phase 847 built the
declaration-list differential — the text a `style` attribute holds, read back as `cssText`, `length`,
the attribute, the declared value and the computed value by this engine, by jsdom 31.0.0's cssstyle
and by Chromium 158.0.0, graded only where the two references agree — and this is one of the six new
causes behind the 498 answers both references refuse. Nothing is fixed yet.

CSS Syntax 3 §4.3.8 consumes an identifier with its escapes decoded, and §4.3.6 does
the same inside a string. Neither happens here: `\63 olor: red` (an escaped `c`) is the
declaration `color: red` to jsdom 31 and Chromium 158 and nothing to this engine, `color: \72 ed`
is `color: red` to them and nothing here, and so is `COLOR: \52 ed`. Phase 847's declaration-list
differential found 124 answers of this shape — 48 for the escaped property name, 40 and 36 for the
two escaped values — and every one is the tokeniser rather than the declaration block.

**Still open:** Escape decoding in the tokeniser, for both an identifier and a string, and the inventory of
where it is needed: a property name in a `style` attribute, a value (`\72 ed`), a custom property
(`--\78 `), a selector in a rule, and a declaration written by `setProperty`. The lane measures the
first two; the others want a probe each before they are claimed.

## Files

`src/css/CssParser.cpp` (the tokeniser), `tests/computed/declaration-ledger.txt`

## Described in

CSS Syntax 3 §4.3.6 (consume a string token), §4.3.8 (ident-like tokens),
`docs/findings/847-what-a-declaration-list-parses-to.md` (cause 1)

## Note

A fix here will take a block of the ledger out at once — the same escape is counted by
`cssText`, `length`, `getPropertyValue` and `getComputedStyle` on one element — which is the
cheapest place to measure it.
