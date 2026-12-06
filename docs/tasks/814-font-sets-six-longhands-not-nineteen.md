# The `font` shorthand sets six longhands where both references set nineteen

**The `font` shorthand sets six longhands where both references set nineteen** since Phase 814 ([phase](docs/phases/814-a-style-declarations-api.md),
[finding](docs/findings/814-what-a-style-declaration-does.md)): Phase 814 built the
declaration-API differential — one script of operations on `element.style`, run by this engine, by
jsdom 31.0.0's cssstyle and by Chromium 158.0.0, graded only where the two references agree — and
this is one of the four causes it found behind the 69 answers both references refuse. Nothing is
fixed yet.

After `setProperty('font', 'italic 12px serif')`, `style.length` is 6 here and 19 in
jsdom 31 and in Chromium 158. The expansion table (`src/js/DomStyleBindings.cpp:1404`) holds
`font-style`, `font-variant`, `font-weight`, `font-size`, `line-height` and `font-family`; CSS
Fonts 4 §6 makes the shorthand also set `font-stretch`, `font-size-adjust`, `font-kerning`,
`font-optical-sizing`, `font-feature-settings`, `font-variation-settings`,
`font-language-override` and the `font-variant-*` longhands, which both references write out and
this engine does not. Seven answers of Phase 814's differential.

**Still open:** The rest of the table, and the reset values CSS Fonts 4 gives each one: a `font` shorthand
resets every longhand it covers, so the ones that are not written take the shorthand's initial
values rather than keeping what was there. That is the part a table alone does not give — a
shorthand that sets 19 longhands has to *set* 19, not merely list them.

## Files

`src/js/DomStyleBindings.cpp` (the `font` expansion table at 1404 and its second copy at
3536, `font` parsing at 1603 and 1893)

## Described in

CSS Fonts 4 §6, `docs/findings/814-what-a-style-declaration-does.md` (cause 3)

## Note

The references agree on all 19 names and on their order in `cssText`, which is what makes
this a question with an answer; the order comes from the expansion table the two of them share.
