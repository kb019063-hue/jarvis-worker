# Phase 1375: A percentage height survives the block-in-inline split

Row `docs/tasks/898-an-image-takes-no-margin-and-no-percentage-width.md`
(row 111 of the table),
[finding 1375](../findings/1375-the-split-box-swallowed-the-share.md).

## What was wrong

The row's width half holds on main — measured 23 December against
Chromium 158 through `tools/watch/chrome.sh --files`, a percentage
width, `max-width`, `min-width` and the one-dimension intrinsic ratio of
CSS 2.1 §10.4 are all equal (`width: 200px` on a 96x96 picture is
`200 x 200` here as there; the row's `200x96` note predates Phase 1279).
The height half of the same family was open in two pieces:

| the box (font `16px/20px monospace`, a 40x20 picture) | Chromium 158 | here before | this head |
| :--- | ---: | ---: | ---: |
| `width:200px; height:50%` in a 300px block, block sibling after | 200 x 150 | 200 x 100 | **200 x 150** |
| `height:50%` alone, block sibling after | 300 x 150 | 40 x 20 | **300 x 150** |
| `inline-block`, `height:50%`, alone in the 300px block | 200 x 150 | 200 x 19 | **200 x 150** |
| the same with the block sibling after | 200 x 150 | 200 x 19 | **200 x 150** |
| the same picture in an **auto-height** block, sibling after | 200 x 100 | 200 x 100 | 200 x 100 |
| the same picture under an auto-height middle div | 200 x 100 | 200 x 100 | 200 x 100 |
| `width:50%; height:60px`, sibling after | 200 x 60 | 200 x 60 | 200 x 60 |
| `width:200px` only (the §10.4 ratio), no sibling | 200 x 100 | 200 x 100 | 200 x 100 |
| `width:200px` only on a 96x96 square, sibling after | 200 x 200 | 200 x 200 | 200 x 200 |
| `height:50%; max-height:100px`, sibling after | 200 x 100 | 200 x 100 | 200 x 100 |

A share of height is of the containing block's height (CSS 2.1 §10.5).
Two places dropped it: the anonymous block that a block sibling's
arrival wraps the inline run into (§9.2.2.1) has a content height that
was never declared, and the inline formatting context took its
children's percentage base from that generated box; and the
atomic-inline branch laid an `inline-block` out with its width only, so
its own share never saw a containing height at all.

## What changed

- `normalize_block_children` marks the anonymous box it creates with
  `split_from_inline` (one bit in LayoutBox's flags byte; `sizeof`
  unchanged, suite 423's budget kept).
- `layout()` passes its `containing_height` to `layout_block`, which
  passes it to `layout_inline_formatting_context`; the context's
  `item_containing_height` falls back to it when the box is a split
  anonymous one and has no declared height of its own.
- The atomic-inline branch calls `layout(available_width,
  containing_height)` — the height the formatting context was laid out
  against, which is the containing block's (the same the replaced branch
  already received through `layout_as_inline_item`).

A real block whose height is content's still makes the share
indefinite — that must not change, and rows 5 and 6 of the table pin it.
Split anonymous boxes never nest (normalization runs once at the
parent's level and an anonymous box holds only inline content), so the
one fallback hop is the whole chain.

## What did not move

The width table of row 111 (measured before the change, unchanged
after): `margin:20px` on a picture, `width:50%`, `max-width`/`min-width`
clamping, `padding` as a share of the containing block's width, and the
one-dimension intrinsic ratio. `object-fit` and `object-position` still
paint nothing differently — that half of the row stays open.

## The suite

`tests/suites/1375-a-percentage-height-in-a-split-line.cpp` — eleven
rows, every expected number Chromium 158.0.0's own answer, measured
page by page with `tools/watch/chrome.sh --files` on 23 December 2026
and compared within 0.05px. `make test` (1202 suites), `make reftests`
(exit 0, the same 40 pre-existing `css-backgrounds` failures),
`check_suites.py` and `make -j1 asan-suite SUITE=tests/suites/1375-…`
all green.
