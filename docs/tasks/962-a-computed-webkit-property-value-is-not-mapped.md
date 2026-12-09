# The computed value of a `-webkit-` property of its own is not mapped

**The computed value of a `-webkit-` property of its own is not mapped** since Phase 962
([phase](docs/phases/962-a-vendor-prefixed-property-is-routed-and-checked.md),
[finding](docs/findings/962-what-a-vendor-prefix-names.md)): the vendor-prefix alias table has
four names that are properties of their own — `-webkit-text-fill-color`, `-webkit-box-orient`,
`-webkit-line-clamp` and `-webkit-tap-highlight-color` — and Phase 962 gave each its declared
grammar. Their computed values were left as the measurement found them.

Both references resolve what these compute to. `-webkit-box-orient: initial` and `inherit`
compute to `horizontal` (the initial, and the parent's orientation) where this engine answers
the empty string, and the two legacy axis keywords map onto the physical ones:
`inline-axis` computes to `horizontal` and `block-axis` to `vertical`. A colour name resolves
the way every colour does — `currentcolor` on `-webkit-text-fill-color` is `rgb(0, 0, 0)`
already — but `inherit` and `initial` answer the empty string here where both references give
the resolved colour. (`-webkit-line-clamp`'s computed value is not a question: jsdom and
Chromium disagree on it. `-webkit-tap-highlight-color`'s is not one either — the two disagree
on the property itself.)

Phase 989 supplies the initial and inherited computed values, resolves colors and
maps box-orient axes; the independent reference trials and their limitations are
recorded in [phase 989](../phases/989-computed-legacy-webkit.md).

**Still open:** Nothing in this task. Chromium and jsdom disagree on line-clamp
and tap-highlight, so those cases are verified against Chromium only; layout
or painting effects are outside this computed-style task.

## Files

`src/css/StyleResolver.cpp`, `src/js/DomStyleBindings.cpp` (the computed-style path)

## Described in

CSS Cascade 4 §3 (`inherit` and `initial` in the computed value), CSS Flexbox §3.1.1 (the
legacy box-orient keywords name the same orientations),
`docs/phases/962-a-vendor-prefixed-property-is-routed-and-checked.md`

## Note

Measure `getComputedStyle(d).getPropertyValue('-webkit-box-orient')` after
`setProperty('-webkit-box-orient', 'inline-axis')` (`horizontal` in both references) and after
`initial` (`horizontal`), and `-webkit-text-fill-color` after `inherit` (`rgb(0, 0, 0)`).
Suite `tests/suites/962-a-vendor-prefixed-property-is-routed-and-checked.cpp` excludes the
computed fields of these names and names this row.
