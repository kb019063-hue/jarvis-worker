# Phase 1181 — an `inline-flex` or `inline-grid` box is laid out as an atomic inline-level box

**Phase 1181, finding 1181.** Claimed 17 December 2026 as row 123 of the
table (`docs/tasks/990-an-inline-flex-or-inline-grid-box-is-laid-out-as-a-block-level-box.md`),
branch `arena/663ed2c6-jarvis-worker`, base `ad47f92`.

The row is left open in the table with this write-up linked from the task's
file instead of struck through, and the budget that decided that has moved
twice: on the claim's base `AGENTS.md` was over its 80,000-byte budget
(80,447), and when Virel's trial asked for the strike on 19 December the
file had room again (79,595 of 80,000 on main `9cdd652`) — but #1092's
landing the same hour put main back over (80,017 on `8e5b25a1`), and a
strike adds to the file, which `tools/ci/check_docs.py` fails a pull
request for while the result is over and the pull request grew it (the
merged tree with the strike in measured 80,233). So the row stands open
until the file is under with room to spare. The task's file opens with
`**Done in Phase 1181**` and keeps one honest `**Still open:**` of the
row's subject (below, "Not asked"), so the row and its file agree.

## What was measured

Three ways are not available for layout: jsdom 31.0.0 has no layout, so the
oracle is Chromium 158.0.8127.0 alone, through `tools/watch/chrome.sh`, with
this engine beside it. All of the row's cases were still wrong on `ad47f92`
before the claim:

| case | engine before | Chromium |
| --- | --- | --- |
| `<div style="display:inline-flex">x</div>` in a 300px block, `font: 10px/12px monospace` | 300px | 6.03px |
| the same with `display: inline-grid` | 300px | 6.03px |
| `<div style="display:inline-flex"><span>a</span></div>` with an inline `::before` of `content: "x"` | 300px | 19.28px |
| the first box followed by text on the line (`…>x</div>tail`) | 300px | 6.03px |

And the shape that shows the box on a line rather than splitting it, the one
`docs/tasks/1151-a-line-is-only-as-high-as-the-inline-flex-or-grid-on-it.md`
holds open (measured there, on `main`):

| in a block with `line-height: 20px`, the box with `line-height: 1` and a 16px font | engine before | Chromium |
| --- | --- | --- |
| height of an `inline-flex` of `text`; top of the next block | 16; 16 | 16; 20 |

The line was the box's own height: the box was a block-level one and the
strut of CSS 2.1 §10.8.1 never met it.

## What was wrong

`getComputedStyle` has answered `inline-flex` and `inline-grid` since Phase
848 — as strings, through `display_serialisation` — but the layout reads the
`Display` enum, and the enum had no inline form of the two: the parser read
`inline-flex` as `Display::Flex` and `inline-grid` as `Display::Grid`. Every
layout decision then followed the block-level answer. `layout_flex` and
`layout_grid` give the container the containing block's width whenever its
own is `auto`, which is right for a block-level container and is the whole
of the row for an inline-level one. The line predicates asked the box type:
`is_block_level_box` lifted `FlexNode`/`GridNode` out of the line and split
the run around it, `establishes_ifc` refused a `FlexNode` child, and
`collect_items` had no branch that would place such a box on a line at all.

## What changed

- `include/litebird/css/StyleResolver.hpp`: `Display::InlineFlex` and
  `Display::InlineGrid`; `is_flex()`/`is_grid()` true for them (they lay out
  as a flex/grid formatting context, and `build_boxes` creates the flex/grid
  box from those accessors); `is_block_level()` keeps them out (CSS Display 3
  §2.1: they are inline-level); a new `is_atomic_inline()` for the three
  atomic inline-level displays, and `is_inline_flex()`/`is_inline_grid()`.
- `src/css/StyleResolver.cpp`: the parser reads the two keywords to the new
  values; the style hash hashes the flex/grid fields for them as it does for
  `flex`/`grid`; blockification (elements and generated boxes, `position`
  out-of-flow or `float`) sends `inline flex` to `flex` and `inline grid` to
  `grid` beside `inline`/`inline-block` to `block` (CSS Display 3 §2.7).
- `src/layout/LayoutTree.cpp`: `is_block_level_box` keeps its guard on the
  atomic inline-level displays rather than the box type, so the box no
  longer interrupts a line or gets lifted out of an inline parent.
- `src/layout/LayoutBox.cpp`: `establishes_ifc` counts such a child as
  inline content; `collect_items` lays it out with the width it is offered
  and gives the line one unbreakable item, the branch `inline-block` already
  had (its `layout()` dispatches to `layout_flex`/`layout_grid`); the
  fragment baseline and the relative-position shift treat it as the atomic
  box it is; `layout_flex` and `layout_grid` shrink an inline-level auto
  width to fit — `min(max-content, max(min-content, available))`, CSS 2.1
  §10.3.9, the clamp `layout_block` applies to `inline-block` — while a
  block-level container, a declared width, and a box that is itself a flex
  or grid item keep the equation they had (the container's algorithm gives
  items their main size, CSS Display 3 §2.7).
- `src/layout/FloatTableLayout.cpp`: the two intrinsic walks treat the box
  as the atomic inline it is (beside an image), so a parent's min/max
  content width wraps beside it instead of adding it as a run.
- `src/render/PaintCommand.cpp`: the four places that asked whether a
  fragment's box is an atomic inline — the atom painter, the text-clip
  walk, the decoration run, the decoration boundary — ask
  `is_atomic_inline()`.

Computed-style strings were untouched: `display_serialisation`,
`blockified_display` and `generated_box_is_item` have known `inline flex`
and `inline grid` since Phase 848.

## Results

- The row's cases: `6.02` against Chromium's `6.03` on all four width cases
  (the engine's monospace advance for these strings rounds a hundredth
  under Chromium's — the `inline-block` control measures the same 6.02
  against the same 6.03), `19.27` against `19.28` for the box with the
  `::before`, a declared `width: 40px` still 40, `max-width: 4px` still 4,
  and the block-level `display: flex` still the containing block's 300.
- The line cases of `docs/tasks/1151-…` (row 169's subject, measured on
  `main` as `16; 16`): the box is 16 high and the next block starts at 20 —
  Chromium's answers — on all four shapes of that table, the `inline-block`
  control among them.
- `make test`: 1066/1066 (the new suite among them).
- `make reftests`: 502 pairs, the disagreements exactly the 138 the ledger
  records — the run exits 0, so no pair moved either way.
- The five lanes (`diff-values`, `diff-declarations`, `diff-style-api`,
  `diff-computed`, `diff-values-mutation`): 0 disagreements, the mutation
  lane's 200 cases all moved.
- The suite is
  `tests/suites/1181-inline-flex-and-inline-grid-are-laid-out-as-block-level-boxes.cpp`,
  every number in it measured on Chromium 158.0.8127.0 first.

## Not asked

An inline element that is itself a flex or grid item keeps the height its
own line boxes give it (`12.5` against Chromium's `12` for `<span>s</span>`
in a 10px/12px container — the same on a block-level flex container, so not
this row's), the baseline of a multi-item `inline-flex` on a line with
text beside it (single-item shapes match), `width: fit-content` on a flex or
grid container whatever its outside display, and percentage widths against
an intrinsic-width parent.
