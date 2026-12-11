# A flex item's block child is laid out at the flex container's width, and a float in an item is not contained in its height

**Still open:** `<div style="display:flex"><div id=i><div id=d style="padding:0 10px"></div>host</div></div>`
in a block 300px wide with `font: 16px/20px monospace`: the item is `38.53px`
wide in both, and its block child is `300px` in the engine and `38.53px` in
Chromium 158.0.8127.0 — the item was laid out at the container's width, its
width was set afterwards, and the child was not laid out again. A float in an
item is not contained either: `<div style="display:flex"><div id=i><i style="float:left;width:10px;height:25px"></i>host</div></div>`
gives an item `48.53px` by `20px` against `48.53px` by `25px`. Measured on 11
December 2026 on this pull request's head and on `main`.

A child with `width: 100%` took the container's width too, and does not since
this pull request (`definite_width` in `src/layout/FloatTableLayout.cpp`); a
child with `width: auto` still does, and so does a child with a percentage
between: `<div style="display:flex"><div id=i style="display:flex;padding:2px;border:1px solid"><div id=d style="width:40%;padding:3px">X X X</div>a…</div></div>`
in a block 160px wide gives an item `100.45px` by `52px` in Chromium, and
`100.43px` by `32px` here — the item is as wide as Chromium's, and its child
was laid out at 40% of the container's 154px (`67.6px`, one line) where
Chromium has 40% of the item's 94.45px (`43.78px`, two lines). A host with
`justify-content: flex-end` justifies its items in the container's width as
well, so that they stand outside the host's own box. Measured on 11 December
2026 on this pull request's head.

## Files

`src/layout/LayoutBox.cpp` (`layout_flex`), `src/layout/FloatTableLayout.cpp`
(`max_content_width`), `tests/suites/`

## Described in

CSS Flexbox 1 §4 (a flex item establishes an independent formatting context
for its contents) and §9.2.3 (the flex base size and the hypothetical main
size); CSS 2.1 §9.4.1 and §9.5 (a float is contained in the block formatting
context it is in);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found beside the mend of the lost case `flex item child width:100%`: the same
host with the child at `width: auto`. Start from where `layout_flex` lays an
item out before its final main size is known.
