# An absolutely positioned box with no inset across a `vertical-rl` block starts at the left, and `getComputedStyle` reads `auto` for the insets of a positioned box

Measured on 8 December 2026 by the landing session against Chromium 158, on
`main` at `3b6e1d5` with Phase 917 (which made a logical inset move the box:
of 54 boxes 13 were where Chromium has them before it and 52 with it, none
lost). The containing block is `position:relative;width:400px;height:200px`,
the box `position:absolute;width:50px;height:20px`.

| the block | the box | where it is here: left, top | Chromium |
| :--- | :--- | :--- | :--- |
| `writing-mode: vertical-rl` | `inset-inline-start: 10px` | `0 10` | `350 10` |
| `writing-mode: vertical-rl; direction: rtl` | `inset-inline-end: 10px` | `0 10` | `350 10` |

With no `left` and no `right` the box is at its static position, which in a
`vertical-rl` block is the block-start edge, the right one. Here it is the
left.

The other thing is older and wider. `getComputedStyle` of `left`, `top`,
`right` and `bottom` of a positioned box is the used length in Chromium
(what CSSOM calls the resolved value); here an inset that was not written
reads `auto`:

| the box, in a horizontal block | `left top right bottom` here | Chromium |
| :--- | :--- | :--- |
| `inset-inline-start: 10px` | `10px auto auto auto` | `10px 0px 340px 180px` |
| `inset-inline-end: 10px` | `auto auto 10px auto` | `340px 0px 10px 180px` |

50 of the 54 boxes of the page differ in that line, and as many in the four
logical names (`inset-inline-start` and the rest), which read the same way.

**Done in Phase 994** ([phase](../phases/994-computed-insets-are-the-used-lengths.md),
[finding](../findings/994-which-insets-a-box-uses.md)): the static position across
a `vertical-rl` block is the block-start edge, and `getComputedStyle` answers the
used `left`, `top`, `right` and `bottom` for a box the layout placed out of flow.
Measured again on `main` at `a7a3bce`: the two boxes of the first table now stand
at `left: 350` as Chromium has them, and a 400x200 containing block reads
`10px 10px 340px 170px`, `0px 0px 350px 180px`, `10px 0px 340px 180px` and
`340px 0px 10px 180px` for the four boxes of the second, Chromium's answers.
A box in the flow still reads `auto` on all four, as it should.

The suite is `tests/suites/994-computed-insets-of-a-positioned-box.cpp`; it is
red on `a7a3bce` at its first assertion.

**Still open:** the four *logical* names, which the last paragraph of this file
groups with the physical ones and which Phase 994 did not change.
`getComputedStyle(el).insetInlineStart` still reads `10px auto auto auto` for a
box whose physical `left` now reads the used length. They need the same used
value mapped back through the box's writing mode, which is a separate place from
the physical four.

**Done in Phase 1099:** the four logical names and their shorthands now
answer the same resolved sides in the element's writing mode and direction.
The phase write-up records remaining physical-layout limitations and the
Chromium comparisons.
