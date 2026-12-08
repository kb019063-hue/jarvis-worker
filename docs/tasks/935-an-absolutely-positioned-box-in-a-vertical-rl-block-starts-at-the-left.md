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
`right` and `bottom` of a positioned box is the used value (CSSOM §9, the
resolved value of the inset properties); here an inset that was not
written reads `auto`:

| the box, in a horizontal block | `left top right bottom` here | Chromium |
| :--- | :--- | :--- |
| `inset-inline-start: 10px` | `10px auto auto auto` | `10px 0px 340px 180px` |
| `inset-inline-end: 10px` | `auto auto 10px auto` | `340px 0px 10px 180px` |

50 of the 54 boxes of the page differ in that line, and as many in the four
logical names (`inset-inline-start` and the rest), which read the same way.

**Still open:** both.
