# An empty item with no width is stretched under `justify-items: center`

**Found in Phase 1661** ([phase](../phases/1661-grid-auto-flow-and-auto-tracks.md)). An item with no
width, no content and no margin in a grid track is stretched to the track by the engine under
`justify-items: center`. Chromium 158 centres it at its content width, which is zero: the box sits at
the middle of the track with a width of 0.

Measured on `main` `956680fe4` (probe `.scratch-next/fg/page4.html` of the phase, not committed): a
grid `auto 50px` with a 30 px first item and an empty second item under `justify-items: center`
puts the second item at `x = 275`, width 0, in Chromium; the engine puts it at `x = 250`, width 50.

**Still open:** the centring of an item whose width is its content (zero here) inside its track, and
the same for `justify-self`.

## Files

`src/layout/LayoutBox.cpp` (the item's width in a grid track).

## Described in

CSS Box Alignment 3 §6 (`justify-items`, `justify-self`), CSS Grid Layout 2 §6.2,
`docs/phases/1661-grid-auto-flow-and-auto-tracks.md`.

## Note

Phase and finding are this task's pull request's number.
