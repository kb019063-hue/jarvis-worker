# The computed `<position>` keeps a `calc()` it could collapse, a zero term and an `em`

**A computed `<position>` is two offsets, and Chromium writes each offset in its
shortest form**: a `calc()` that is only a percentage is that percentage, a term
of zero length is gone, and a font-relative unit is resolved to pixels. The
engine writes what the fold produced. Measured against Chromium 158.0.0 on
29 December 2026 through `tools/watch/chrome.sh`, on the page

`tests/suites/1582-object-position-keeps-a-negative-offset.cpp` holds:

     written                Chromium's computed value   the engine's
     calc(5%) 0             5% 0px                      calc(5%) 0px
     calc(5% + 0px) 0       5% 0px                      calc(5% + 0px) 0px
     calc(50% + 50%) 0      100% 0px                    calc(100%) 0px
     right calc(5%) bottom 0  95% 100%                  calc(95%) 100%
     -2em -3em              -32px -48px                 -2em -3em
     right -2em bottom -2em calc(100% + 32px) calc(100% + 32px)  calc(100% + 2em) calc(100% + 2em)

Three rules, then, and each one is a rule of the *computed* value rather than of
a fold: a calculation whose terms are all percentages is resolved into one
percentage, a zero term does not change a sum and is not written, and a
`<length>` that names a font is resolved against the font at computed-value time
(CSS Values 3 §5.1). They were found while mending `object-position`'s
negative offsets and its far-edge fold (Phase 1582) and none of them was mended
there, because all three change the shape of every computed length in the engine
and not the shape of one property's fold. `background-position` folds a far edge
the same way and answers the same three things wrongly.

**Still open:** all of it — the collapsing, the zero term and the unit. The
`<length>` one wants the element's font size at the computed door, which the
`<position>` code does not ask for today; the other two want the calc form's
folded terms, which `litebird::canonicalize_calc_folded` already has in hand.

## Files

`src/js/DomStyleBindings.cpp` (`object_position_one`, `position_far`,
`computed_value`), `include/litebird/css/Calc.hpp` (the folded form),
`tests/suites/1582-object-position-keeps-a-negative-offset.cpp`

## Described in

[Phase 1582](../phases/1582-object-position-keeps-a-negative-offset.md),
[finding 1582](../findings/1582-the-offset-that-was-not-a-width.md); a
`<length-percentage>` and its computed value: CSS Values 3 §5.1, §8.1; a
`calc()` of percentages: CSS Values 3 §8.1; the same fold in
`background-position`: `docs/tasks/1155-a-layered-backgrounds-computed-position-is-out-of-order.md`.

## Note

The oracle is the one every `<position>` read uses: write the value on a `div`,
then ask `el.style.getPropertyValue('object-position')` and
`getComputedStyle(el).objectPosition`. In each line above the declaration agrees
and only the computed value differs, so nothing here is about the grammar.
