# Phase 1631 — a split inline element is one flex or grid item

**Phase 1631, [finding 1631](../findings/1631-the-split-pieces-were-items-of-their-own.md).**
The still-open paragraph of
[the inline-flex row](../tasks/990-an-inline-flex-or-inline-grid-box-is-laid-out-as-a-block-level-box.md)
(host `docs/tasks/990-an-inline-flex-or-inline-grid-box-is-laid-out-as-a-block-level-box.md`):
a flex or grid container's height through an inline element it holds. The
simple case it measured — `<span>s</span>` in an `inline-flex` under
`font: 10px/12px monospace`, `12.5px` here against Chromium 158's `12px` —
has answered `12px` since Phase 1276 blockified the unsplit inline item;
suite 1631 keeps it as a control. What was left is the split form, named in
Phase 1276's still-open list: an inline element whose build was split
around block-level descendants was not one item here, where the browser
blockifies the element and lays one (CSS Display 3 §2.7; CSS Flexbox 1 §4;
CSS Grid 1 §4).

## What was wrong

In a 300px cell with `font: 10px/12px monospace`, measured on `main`
`5a58280` with `--dump-layout`:

| the container's child | here before | one item (the browser's shape) |
| :--- | :--- | :--- |
| `inline-flex` > `<span>before<div style="height:30px">in</div>after</span>` | `78.27 × 30` (three items in a row) | `36.12 × 54` |
| `inline-flex` > `<span><div …>in</div>after</span>` | `42.14 × 30` | `30.10 × 42` |
| `inline-flex` > `<span>before<div …>in</div></span>` | `48.16 × 30` | `36.12 × 42` |
| `inline-flex` > `<span><b>bold<div …>in</div>tail</b></span>` | `60.21 × 30` | `24.08 × 54` |
| `inline-grid` > the first span | `36.12 × 54` as three rows | `36.12 × 54` as one item |

`split_inline_box_around_blocks` (CSS 2.1 §9.2.1.1) stands an inline
element's pieces and its lifted blocks as siblings in the container, and
`normalize_flex_or_grid_children` then left the pieces alone
(`inline_box_is_its_element_only_box` is false for them), so flex laid
piece, block and piece side by side and the line/grid row took the tallest
alone. The grid answers happened to stack to the same height as three
items; the element's own rectangle and the flex row did not.

## What changed

`src/layout/LayoutTree.cpp` only, in the flex/grid child normalization:

- `split_item_element(container, ch)` names the inline element of the
  container a box belongs to through the split: an inline piece of an
  element whose parent is the container's element, or a lifted block
  descendant of such an element (found by walking the box node's parent
  chain). A genuine block child answers null — its parent is the container
  — so three separate children in a row are never gathered.
- Before the item walk, each maximal run of one element's boxes that holds
  at least one of its inline pieces is gathered by
  `blockified_split_element_item`: the element's style with
  `display: block` (the Phase 1276 item), the pieces inside shedding the
  box model to the item (`inherited_only`, as there), and
  `normalize_block_children` wrapping the inline runs so the text stands as
  line boxes above and below the block.
- `tests/suites/1631-a-split-inline-element-is-one-flex-or-grid-item.cpp`:
  the simple control, the split item in `inline-flex` and `inline-grid`
  (the element's rectangle is the item's; the lifted block stands 12px
  into it), the leading- and trailing-block forms, the nested-inline form,
  and the three-separate-children control that must stay three items.

## How it was verified

- `make -j2 suite SUITE=tests/suites/1631-a-split-inline-element-is-one-flex-or-grid-item.cpp`
  prints **1 suite(s) passed**. Before the change it failed at the split
  item's width/height (line 84); the control passed throughout.
- The neighbouring suites pass alone: 1181 (inline-level flex/grid boxes),
  1276 (the inline flex item's rectangle) and 990 (the generated box).
- `make -j2 test` in this sandbox was killed by memory at the fetch-request
  suite after 1,367 suites passed; that suite alone passes at once, and the
  remaining stretch from it (16 suites) passes in a fresh process — 1,384
  engine suites in all, in two processes. The one-process run is CI's to
  make with its memory.
- `--dump-layout` on the measured pages above: every split form answers the
  one-item column; the separate-children control is unchanged at
  `78.27 × 30`.
- The rest of the done list, on this head: `make conformance` 1,973/1,973;
  `make js-conformance` 1,202/1,203 (0 crashes, 0 timeouts);
  `make dom-conformance` 678/678; `make url-conformance` 1,188/1,188;
  `make xml-conformance` 1,718/1,718 (2,585 documents);
  `make wpt` 19,735/20,800 subtests in 507 files, 1,065 listed failures,
  **0 unlisted**; `make diff-trees` 1,500 trees equal in each of its four
  runs; `make diff-xml` 4,000 documents, 0 DIFFER, and 3,000/3,000 round
  trips. `make fuzz` wants the sanitizer build, which is CI's here (see the
  pull request for the own-suite sanitizer run).

## What is still open

- A split inline element holding **only** block-level children (no inline
  piece to take its style from — `<span><div>a</div><div>b</div></span>` in
  a flex row) still stands as its blocks, side by side. Phase 1276 named
  the split element generally; this phase takes the forms that hold a
  piece, which are the ones that misstate the container's height in the
  measured row. The style of an element with no piece is not in the tree
  normalization walks, so gathering it wants the split record threaded
  through, a piece of work of its own.
- Nothing else. The unsplit item's line-height (the row's measured case)
  has been the browser's since Phase 1276.
