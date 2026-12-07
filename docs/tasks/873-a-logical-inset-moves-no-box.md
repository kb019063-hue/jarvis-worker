# A logical inset moves no box, and loses to a physical one written before it

Phase 789 gave `top`, `right`, `bottom` and `left` the computed value of a
logical inset. Tried on 7 December 2026 by the landing session, `main` at
`966c74d`: eight boxes, the computed values against jsdom 31 and the place of
each box against the standard. Six of the eight compute as jsdom. Three things
are open.

**Layout reads none of the logical insets.** The computed value is right and
the box does not move:

| the box | `getComputedStyle` | the box is at | by the standard |
| :--- | :--- | :--- | :--- |
| `position:relative; inset-block-start:7px; inset-inline-start:3px` | `top: 7px; left: 3px` | 8, 8 | 11, 15 |
| `position:relative; inset-block:3px 4px; inset-inline:5px 6px` | `top: 3px; right: 6px; bottom: 4px; left: 5px` | 8, 98 | 13, 101 |
| `position:absolute; inset-inline-end:10px; inset-block-end:5px` in a relative block 40px high | `right: 10px; bottom: 5px` | 8, 58 | 732, 83 |
| `position:relative; inset:5px 6px 7px 8px`, for comparison | `top: 5px; … left: 8px` | 16, 33 | 16, 33 |

**A logical inset written after its physical partner loses.**
`top: 9px; inset-block-start: 2px` computes `top: 9px`, and jsdom says `2px`:
the two name one value, and the later declaration wins (CSS Logical
Properties 1, the logical property groups). The other order, `inset-block-start: 2px; top: 9px`, is
right. Phase 789 maps "when the physical counterpart has no declaration".

**A vertical writing mode is not mapped.** `writing-mode: vertical-rl;
inset-block-start: 7px; inset-inline-start: 3px` computes `right: 7px;
top: 3px` in jsdom and all four `auto` here. Phase 789 says `horizontal-tb`
only.

**Still open:** all three.

## Files

- `src/layout/LayoutBox.cpp`: where `top`, `right`, `bottom` and `left` are
  read for a positioned box.
- `src/css/StyleResolver.cpp`: the cascade layout reads.
- `src/js/DomStyleBindings.cpp`: the computed values, for the order of the
  declarations and the writing mode.

## Described in

- [A logical inset is also its physical one](781-a-logical-inset-is-also-its-physical-one.md),
  the task Phase 789 did.
- `docs/phases/789-logical-insets-compute-their-physical-partners.md`.

## Note

Found by the landing session's trial of #789. The row #789 did was about the
computed values and it did them; these three were not in it.
