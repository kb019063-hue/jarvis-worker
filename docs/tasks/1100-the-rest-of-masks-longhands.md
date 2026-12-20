# The rest of `mask`'s longhands

Phase 1100 made `mask` an inline shorthand covering the two of its eight
longhands that are properties of this engine, `mask-image` and `mask-repeat`.
The other six are not properties here: `mask-position`, `mask-size`,
`mask-origin`, `mask-clip`, `mask-composite` and `mask-mode`. A layer's
position, size, boxes, operator and mode are taken by the shorthand's grammar
and dropped, so the text the shorthand writes does not have them —
`mask: luminance url(a.png)` reads `url("a.png")` here and
`url("a.png") luminance` in Chromium 158, and
`mask: url(a.png) center / contain no-repeat` reads `url("a.png") no-repeat`
against the browser's `url("a.png") center center / contain no-repeat`, and
`mask: space, round` — whose image list the browser reads as two layers —
is written here as `mask-image: none; mask-repeat: space, round;` and not as
one declaration. The computed values of the two longhands that do exist agree
with the browser; what disagrees is the declared text of the shorthand and
anything a page reads from the six properties, which are expandos here. The
1,111 lines `tests/computed/1100-mask-override` still differs on, of 11,617,
are this: `cssText` 441, the declared `mask-image` 216 (below), the declared and
computed `mask` 406, and 24 gradient colours.

**Still open:** make the six longhands properties with their own grammars,
initial values and computed values (`mask-mode` `match-source`, `mask-position`
`0% 0%`, `mask-size` `auto`, `mask-origin` `border-box`, `mask-clip`
`border-box`, `mask-composite` `add`), have the shorthand write them, and give
back a layer's text from them as Chromium does. `mask-border-*` — eight
longhands, all `initial`-reset by `mask` — has no properties here either and
nothing to reset, so a page that writes `mask` after `mask-border` keeps what
it wrote; that belongs with the same work. Painting of a mask is separate again
and is not asked for here.

**Done in Phase 1288**
(`docs/phases/1288-the-rest-of-masks-longhands.md`, finding 1288): the six are
properties with their own grammars, initial values and computed values, `mask`
writes them and reads a layer back out of them, and the lists are cut or
repeated to the number of computed images as the browser's are.
`tests/computed/1100-mask-override` differs on 86 of its 11,617 lines now (it
was 1,087), with 1,001 mended and none lost; what is left is a computed `mask`
whose layers are cut in the other direction and the keyword `initial` written
for a longhand. `mask-border-*` is not written, because Chromium 158 has no
such property to reset.

## Files

`src/js/DomStyleBindings.cpp`, `tests/computed/1005-mask-repeat.html`,
`tests/computed/1005-mask-repeat.js`

## Described in

[Phase 1100](../phases/1100-the-mask-shorthand-sets-its-longhands.md),
[finding 1100](../findings/1100-a-shorthands-text-is-only-what-reads-back.md),
CSS Masking 1 §7.10–§7.11.

## Note

The `1005-mask-repeat` trial is the largest page of this family (497 lines) and
the same `try.sh` command runs it.
