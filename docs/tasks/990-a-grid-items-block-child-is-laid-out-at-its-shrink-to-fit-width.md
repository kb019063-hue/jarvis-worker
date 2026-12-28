# A grid item's block child is laid out at its shrink-to-fit width: a percentage width is resolved against it

~~**Still open:** `<div style="display:grid"><div id=h style="display:inline-block;padding:2px;border:1px solid"><div id=d style="width:40%;padding:3px">X X X</div>a<span style="display:block;width:17px;height:9px;margin:2px"></span>b</div></div>`
in a block 160px wide with `font: 16px/20px monospace`: the host is 160px wide
in both, and its block child is 27.67px by 66px in the engine and 67.59px by
26px in Chromium 158.0.8127.0 — the child was laid out at 40% of the 54.16px
the inline-block shrinks to, and not laid out again at 40% of the 154px it is
stretched to. The host is 125px high against 85px. In a block that is not a
grid container the host is 60.17px wide in both and the child is right.
Measured on 11 December 2026 on this pull request's head and on `main`, on
plain elements and through a generated box alike~~ **Done in Phase 1226**
([phase](../phases/1226-a-grid-items-block-child-is-laid-out-at-its-shrink-to-fit-width.md),
[finding](../findings/1226-a-grid-items-block-child-is-laid-out-at-its-shrink-to-fit-width.md)):
an in-flow flex or grid item that the container's algorithm stretches now
fills the area and its children are placed in it, so the host is 160 by 85
and the 40% child 67.59 by 26 as in Chromium, and an item the algorithm
does not stretch keeps the shrink-to-fit that answers fit-content against
the area. `tests/suites/1226-a-grid-items-block-child-is-laid-out-at-its-shrink-to-fit-width.cpp`
holds the row's case, the non-grid control, the inline path and the flex
item: it fails on `main` at the host's height and passes at the phase's
head. Nothing of this row is left.

## Files

`src/layout/LayoutBox.cpp` (the shrink-to-fit width of an inline-block,
`layout_grid`), `tests/suites/`

## Described in

CSS 2.1 §10.3.9 (the shrink-to-fit width) and §10.2 (a percentage width is
resolved against the containing block's width); CSS Grid 1 §6 (a grid item is
stretched in its grid area);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found on the page of 11 December that compares the lines `main` and this pull
request both get wrong: a block `::before` with `width: 40%` in an
`inline-block` host that is a grid item wraps to three lines where Chromium
has one. Start from where the inline-block's content is laid out at the
shrink-to-fit width and the box's width is set to the grid area's afterwards.
