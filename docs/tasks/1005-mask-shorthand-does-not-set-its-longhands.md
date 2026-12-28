# A `mask` shorthand does not set its longhands

Phase 1005 made `mask-repeat` a known property, but the existing `mask`
shorthand was stored whole and did not expand to its longhands. For example,
`style.maskRepeat = 'round'; style.mask = 'none'` left the declared
`mask-repeat` as `round` here and its computed value empty; Chromium 158
returns `repeat` for both. `mask: none space` similarly failed to set `space`,
and CSS-wide shorthand values were not expanded. The separate 32-line
`tests/computed/1005-mask-shorthand.{html,js}` trial had 32 browser differences
both before and after Phase 1005, with none lost.

**Done in Phase 1100** (`docs/phases/1100-the-mask-shorthand-sets-its-longhands.md`,
finding 1100): `mask` is an inline shorthand covering the two of its longhands
that are properties here, `mask-image` and `mask-repeat`, and the cascade takes
it apart as well as the style object does. It takes the whole `#`-list grammar
— a layer with or without a reference, position and `/` size words, repeat
words, boxes, composite and mode — refuses a layer whole when the grammar does
(`mask: cover`, `mask: none center / cover contain`, `mask: url(a.png)
url(b.png)`), writes one image and one repeat per layer (the image `none`, the
repeat `repeat`, where the layer writes none), resets both through the CSS-wide
path, and writes its text only when that text reads back as the same two
longhands. All 32 questions of `1005-mask-shorthand` and the 1 of
`1005-mask-cascade` are answered as Chromium answers them, and none that main
answered are lost — including the 11,617 readings of
`tests/computed/1100-mask-override`, where the first version of this phase lost
96 and this one loses none.

**Still open:** the six other longhands `mask` covers are not properties here,
so a layer's position, size, boxes, operator and mode are dropped and its
stored text does not have them; `mask-border-*` is not reset. That is
[task 1100](1100-the-rest-of-masks-longhands.md).

## Files

`src/js/DomStyleBindings.cpp`, `tests/suites/1100-mask-shorthand.cpp`,
`tests/suites/244-a-function-is-a-grammar-too.cpp`,
`tests/computed/1100-mask-override.html`, `tests/computed/1100-mask-override.js`,
`tests/computed/1005-mask-shorthand.html`, `tests/computed/1005-mask-shorthand.js`

## Described in

[Phase 1100](../phases/1100-the-mask-shorthand-sets-its-longhands.md),
[finding 1100](../findings/1100-a-shorthands-text-is-only-what-reads-back.md),
[Phase 1005](../phases/1005-mask-repeat-cssom.md), CSS Masking 1 §7.10.

## Note

Run `tools/watch/try.sh tests/computed/1005-mask-shorthand` with a freshly
built main binary at `$WATCH_STATE/pm/litebird`, `TRY_LOT=build/litebird` and
`WATCH_SANDBOX=$PWD`. The page of the return is
`tools/watch/try.sh --cases ' | ' tests/computed/1100-mask-override`.
