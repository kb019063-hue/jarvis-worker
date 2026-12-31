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

**Done in Phase 1032** ([phase](docs/phases/1032-the-font-shorthand-sets-nineteen-longhands.md),
[finding](docs/findings/1032-the-font-shorthand-sets-nineteen-longhands.md), suite
`tests/suites/1032-the-font-shorthand-sets-nineteen-longhands.cpp`): the shorthand sets all
nineteen, and each of the twelve it does not spell takes its reset value rather than keeping what
was there.

**The order, done in Phase 1173**
([phase](../phases/1173-the-font-shorthand-hands-its-nineteen-out-in-the-browsers-order.md),
[finding](../findings/1173-the-order-was-the-engine-s-own.md), suite
`tests/suites/1173-the-font-shorthand-hands-its-nineteen-out-in-the-browsers-order.cpp`): the
nineteen are handed out in Chromium 158's order, as `style[i]` and in an expanded cssText, where
Phase 1032 kept an order of the engine's own — the seven `font-variant-*` longhands first and the
six resets after them, where the browser puts the six resets between `font-variant-alternates` and
`font-variant-position`.

**Still open:** the order a system font (`font: caption`) lists its nineteen empty declarations
in, which is a Chromium order of its own and differs from the one above; and a stylesheet's
declaration list that writes a longhand after a `font` — Chromium keeps the list whole, expands
the shorthand where it stands and puts the later declaration after the block, where this engine
expands at parse time and the later longhand takes its slot in the order. Both are three lines
of the page `fo` and are written up in the phase file.

## Files

`src/js/DomStyleBindings.cpp` (`font_longhands()`, `font_variant_longhands()`, `take_apart`'s
`font` branch, and the `font` branches of `serialize_inline` and `serialize`)

## Described in

CSS Fonts 4 §6, `docs/findings/814-what-a-style-declaration-does.md` (cause 3),
`docs/findings/1173-the-order-was-the-engine-s-own.md`

## Note

The references agree on all 19 names and on their order, which is what makes this a question
with an answer; the order is the one Chromium 158 hands out, written out whole in
`font_longhands()` because `font_variant_longhands()`' order is `font-variant`'s own and the
seven are not contiguous in `font`'s block.
