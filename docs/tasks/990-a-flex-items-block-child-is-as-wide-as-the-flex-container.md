# A flex item's block child is laid out at the flex container's width, and a float in an item is not contained in its height

**Answered since Phase 1273** ([phase](../phases/1273-a-flex-items-block-child-is-laid-out-at-the-flex-containers-width.md),
[finding](../findings/1273-a-flex-items-block-child-was-laid-out-at-the-flex-containers-width.md)):
the item is laid out again at the main size the flex algorithm gave it, with
its declared `width` given up to that answer, so the item's block child, its
`width: 100%` and percentage children, and the items a `justify-content`
puts in the host's line all stand where Chromium 158 puts them; and
`establishes_bfc()` answers yes for an in-flow child of a flex container, so
a float inside an item is contained by it and the item's height grows to the
lowest float.

**How it was:** in a block 800px wide (`font: 16px/20px monospace`, "host"),
the item was 38.53px in both engines and its block child 800px here against
38.53px in Chromium 158; a `width: 100%` child answered 800px against
38.53px; a `width: 50%` child 406px against 25.27px; a 40% child of a
nested flex item 67.6px (one line) against 43.78px (two lines); an item
holding a 10px by 25px float answered 48.53px by 20px against 48.53px by
25px; and a host with `justify-content: flex-end` stood its 200px item at
260px against 0px. Suite 1273's page of 14 rows answers 14 of 14 rows as
Chromium on this branch's head; on `main` (`0af84bab`) 7 of the 14 do —
the three `flex-grow` second items, the float row's two heights, and the
`flex-end` host's second item. Measured on 20 December 2026 on this pull
request's head and on `main`.

**Still open:** a **table item** keeps the probe's contents: `layout_table`
works its width out of its own columns, so laying it out again at the flex
algorithm's answer would be a second table layout, not a second line of the
same one, and this phase did not make it. A float in a **grid item** is row
107's question ("A grid item's block child is laid out at the grid
container's width, and a float in an item is not contained in its height"),
with Phase 1226 beside it; `establishes_bfc()` answers only for flex
containers here. And `display: inline-flex` with a float answers a host
height of 0 against Chromium's 10px — untouched by this phase (the row's
pages read the same before and after it) and row 1160's.

## Files

`src/layout/LayoutBox.cpp` (`layout_flex`, `mark_subtree_needs_layout`,
the width clamps), `src/layout/FloatTableLayout.cpp` (`establishes_bfc`),
`tests/suites/1273-a-flex-items-block-child-is-laid-out-at-the-flex-containers-width.cpp`

## Described in

CSS Flexbox 1 §4 (a flex item establishes an independent formatting context
for its contents) and §9.2.3 (the flex base size and the hypothetical main
size); CSS 2.1 §9.4.1 and §9.5 (a float is contained in the block formatting
context it is in) and §10.4 (the used width of an over-constrained box);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found beside the mend of the lost case `flex item child width:100%`: the same
host with the child at `width: auto`. Start from where `layout_flex` lays an
item out before its final main size is known.
