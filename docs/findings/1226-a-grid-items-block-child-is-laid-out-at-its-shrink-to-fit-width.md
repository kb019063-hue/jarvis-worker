# Finding 1226 — a grid item's block child is laid out at its shrink-to-fit width

Status: **fixed by Phase 1226** (this pull request). Row 118 of the table,
`docs/tasks/990-a-grid-items-block-child-is-laid-out-at-its-shrink-to-fit-width.md`.
Oracle: Chromium 158.0.8127.0 through `tools/watch/chrome.sh`; jsdom 31.0.0
has no layout and grades nothing here.

## The cause

A flex or grid item is blockified (CSS Display 3 §2.7): the engine already
reports `display: block` for an element whose raw display says
`inline-block` inside a grid or flex container, and the layout tree gives it
a block box. The width paths did not know that. `layout_block`'s §10.3.9
shrink-to-fit asks the style, and the style still says `inline-block`:

    display: inline-block, in a grid      raw display: InlineBlock
    layout_block, width auto              shrink-to-fit: min(max-content,
                                           max(min-content, area))
                                          Chromium: the area

So the item's children were placed in the shrunken width, and the grid's
stretch then wrote the area's width onto the box (`layout_grid`,
`AlignItems::Stretch`) without placing them again. The `width: 40%` child
answered 40% of the shrink-to-fit content box (54.17px of a 60.17px box)
where Chromium answers 40% of the area (154px of 160), and the host's
height followed the wrapped child: 125 against 85. In a row flex container
the same shape appeared from the other side: the first pass laid the item
at a heuristic width, and `layout_flex` assigned the algorithm's main size
to the box afterwards without placing the children at it.

## The fix

`item_lays_out_at_its_area` answers whether the container's algorithm
gives the item the width it lays out at: a grid item whose inline axis
resolves to `stretch`, and a row flex item, whose main size the algorithm
assigns. `layout_block` and `layout_inline_formatting_context` skip the
shrink where it does, so the item fills that width and the children are
placed in it; where the algorithm does not stretch the item —
`justify-self: start` or `center` in a grid, `align-self: flex-start` in a
column flex container — the shrink stays and answers fit-content against
the area, which is what Chromium 158 gives those (52×84, not 240×44).
Out-of-flow and floated boxes keep their shrink-to-fit (CSS 2.1 §10.3.7
and §10.3.5), and `width: fit-content` keeps its formula.

After the flex algorithm assigns a row item's main size, `layout_flex`
marks the item's subtree dirty and lays it out again at that size — a box
whose own flags are clear returns at the top of `layout()`, so the children
have to be marked too — with `width_basis_override` set to the container's
inner size so the item's own percentages keep their basis (CSS Flexbox 1
§4.2), and the algorithm's size written back afterwards so the style's
min/max clamps cannot pull the box under what the growth gave it.

`tests/suites/1226-a-grid-items-block-child-is-laid-out-at-its-shrink-to-fit-width.cpp`
holds the row's case, the non-grid control, the inline path and the flex
item: it fails on `main` at the host's height and passes here.
