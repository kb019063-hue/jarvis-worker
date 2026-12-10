# A `mask` shorthand does not set its longhands

Phase 1005 makes `mask-repeat` a known property, but the existing `mask`
shorthand is stored whole and does not expand to its longhands. For example,
`style.maskRepeat = 'round'; style.mask = 'none'` leaves the declared
`mask-repeat` as `round` here and its computed value empty; Chromium 158
returns `repeat` for both. `mask: none space` similarly fails to set `space`,
and CSS-wide shorthand values are not expanded. The separate 32-line
`tests/computed/1005-mask-shorthand.{html,js}` trial had 32 browser differences
both before and after Phase 1005, with none lost.

**Still open:** decompose and reset the `mask` shorthand's longhands with the
correct single- and multi-layer grammar, CSS-wide values, precedence and
serialization, in stylesheet and CSSOM paths. Measure other mask longhands and
mask painting separately; Phase 1005 did not implement them.

## Files

`src/js/DomStyleBindings.cpp`, `src/css/CssParser.cpp`,
`tests/computed/1005-mask-shorthand.html`, `tests/computed/1005-mask-shorthand.js`

## Described in

[Phase 1005](../phases/1005-mask-repeat-cssom.md), CSS Masking 1 §7.10.

## Note

Run `tools/watch/try.sh tests/computed/1005-mask-shorthand` with a freshly
built main binary at `$WATCH_STATE/pm/litebird` and `TRY_LOT=build/litebird`.
