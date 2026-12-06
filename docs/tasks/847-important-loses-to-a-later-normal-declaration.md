# `!important` loses to a later normal declaration in one block

**`!important` loses to a later normal declaration in one block** since Phase 847 ([phase](docs/phases/847-a-declaration-list-parsed-and-serialised.md),
[finding](docs/findings/847-what-a-declaration-list-parses-to.md)): Phase 847 built the
declaration-list differential — the text a `style` attribute holds, read back as `cssText`, `length`,
the attribute, the declared value and the computed value by this engine, by jsdom 31.0.0's cssstyle
and by Chromium 158.0.0, graded only where the two references agree — and this is one of the six new
causes behind the 498 answers both references refuse. Nothing is fixed yet.

`style="color: red !important; color: blue"` keeps `color: red !important;` in jsdom 31 and in
Chromium 158 and keeps `color: blue;` here. CSS Cascade 4 §6.1 compares importance before
specificity and before order, so within one declaration block a normal declaration cannot override an
important one however late it comes. This is not a parsing defect: the block decides its winner in the
order the declarations arrived, so the last one wins whatever its priority. 26 answers of Phase 847's
differential.

**Still open:** The declaration block's winner: importance first, then what the block already does. The lane
asks it through a `style` attribute because that is where one block is visible on its own; a
stylesheet with the same two declarations in one rule is the same question and should be probed with
it.

## Files

`src/css/StyleResolver.cpp` (the cascade), `src/css/CssParser.cpp` (the declaration block)

## Described in

CSS Cascade 4 §6.1 (importance), §6.4 (the cascade sort order),
`docs/findings/847-what-a-declaration-list-parses-to.md` (cause 6)

## Note

Phase 806's differential found the computed style of `all: initial` ignoring the cascade in
another way; this one is a single block's ordering, which is the smaller and more fundamental case.
