# Finding 1181 — an `inline-flex` or `inline-grid` box is laid out as a block-level box

Status: **fixed by Phase 1181** (this pull request). Row 123 of the table,
`docs/tasks/990-an-inline-flex-or-inline-grid-box-is-laid-out-as-a-block-level-box.md`.
Oracle: Chromium 158.0.8127.0 through `tools/watch/chrome.sh`; jsdom 31.0.0
has no layout and grades nothing here.

## The cause

The enum has no inline form of `flex` and `grid`. `getComputedStyle` has
answered `inline-flex` since Phase 848 — the pair is a string path,
`display_serialisation` maps `inline flex` to `inline-flex` — but the layout
reads `Display`, and the parser folded both keywords into `Display::Flex`
and `Display::Grid`. From there every decision took the block-level answer:

    display: inline-flex   parsed as   Display::Flex
    layout_flex, width auto           containing block's width: 300px
                                      Chromium: 6.03px (the content's)

`layout_flex` and `layout_grid` give the container the containing block's
width when its own is `auto`, which is what a block-level container wants
and the whole of the row for an inline-level one. The line predicates asked
the box type rather than the display: `is_block_level_box` returned true
for `FlexNode`/`GridNode`, so the box took a line of its own and split the
run around it (`x <div style="display:inline-flex">y</div> z` broke in
three), `establishes_ifc` refused a `FlexNode` child, and `collect_items`
had no branch that could place such a box on a line — the box had no
atomic-inline sibling the way `inline-block` does.

## The fix

`Display::InlineFlex` and `Display::InlineGrid`, parsed from the two
keywords, with `is_flex()`/`is_grid()` true for them (the box type follows
those accessors in `build_boxes`) and `is_block_level()` false (CSS Display 3
§2.1: they are inline-level). The participation predicates —
`is_block_level_box`, `establishes_ifc`, `collect_items`, the intrinsic
walks, the atom painter — ask a new `is_atomic_inline()` that names all
three atomic inline-level displays, the guard `is_block_level_box` already
preferred over the box type for `inline-block`. `layout_flex` and
`layout_grid` shrink an inline-level auto width to fit
(`min(max-content, max(min-content, available))`, CSS 2.1 §10.3.9) beside
the block equation they already had, and blockification sends the inline
forms to `flex`/`grid` when the box is out of flow or floated (CSS Display
3 §2.7), as it already sent `inline`/`inline-block` to `block`.

## What is still open of the row's subject

Nothing the row pins: all four width cases answer Chromium within the
font's hundredth. An inline element that is a flex or grid item still gets
the height its own layout gives it rather than the line's (pre-existing on
a block-level container, and a line-height matter of its own), the baseline
of a multi-item `inline-flex` beside text was not measured beyond the
single-item shapes of the suite, and `width: fit-content` on a flex or grid
container is not read by `layout_flex`/`layout_grid` at all.
