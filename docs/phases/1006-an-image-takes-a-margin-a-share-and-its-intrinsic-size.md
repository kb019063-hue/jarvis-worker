# Phase 1006 — an image takes a margin, a percentage width is a share, and the intrinsic size finally applies

Row 132 (`docs/tasks/898-an-image-takes-no-margin-and-no-percentage-width.md`)
measured seventeen lines in a 400px block. Every one of them was wrong for the
same small reason: a replaced element's box was built once, from its `style`
alone, and no layout rule ever saw it again.

## The rule

CSS 2.1 §10.3.2 makes an inline replaced element an **atomic inline-level box**.
Its used size is the first of `width`, the intrinsic size and 300px that
applies; a percentage width is a share of the **containing block's width**, not
a number of pixels; `min-width` and `max-width` then clamp it (§10.4). Its
margins, on an inline box, apply horizontally (§8.3) and pull the pen back when
negative. CSSOM View §6 makes `getBoundingClientRect` the union of **border
boxes**, and HTML §15.3.3 makes the `width`/`height` attributes a presentational
hint that loses to any `width` in the cascade — and a **share** when written
with `%`.

| on the `<img>`, 400px block | before | after |
| :--- | :--- | :--- |
| `margin-left: 20px; width: 20px` | drawn from x 0 | from 20 |
| `margin-left: -10px` | from 0 | from -10 |
| `margin-left: 5%` | from 0 | from 20 |
| `display: block; margin-left: 20px` | from 0 | from 20 |
| `width: 50%` | 0 wide | 200 |
| `display: block; width: 50%` | 0 wide | 200 |
| `width: calc(100px + 25%)` | 100 | 200 |
| the attribute `width="50%"` | 50 | 200 |
| `width: 300px; max-width: 50%` | 300 | 200 |
| `width: 300px; max-width: 100px` | 300 | 100 |
| `width: 20px; min-width: 100px` | 20 | 100 |
| no `width` at all (the intrinsic size) | 0 | 96 |

## What the work is

Five causes, in three files.

1. **The width attribute was read as pixels.** `std::stof(element->get_attribute("width"))`
   read `"50%"` as `50` and dropped the sign — so `width="50%"` was fifty
   pixels rather than half the block. The attribute now goes through the
   resolver's own length parser, which understands every unit a declaration
   does, and a trailing `%` is recorded as `width_percent` for layout. The
   parser was private to `StyleResolver`; `length_value` is a public one-line
   door to it, because no declaration wrote this value.
2. **The intrinsic size was unreachable.** When nothing else said anything, the
   branch wrote `0.0f` into `style->width` — and `layout_image` only asks its
   own image for a size when the style is **below zero**. So an `<img>` nobody
   sized was zero by zero. It is now the decoded image's size, which is what
   §10.3.2 says and what the task file's "comparison" row assumed all along.
3. **`layout_image` ignored the percentages and the constraints.** It read
   `s.width` and nothing else. It now calls `resolve_percentages` against its
   containing width first (so `50%` is 200 in a 400px line and
   `calc(100px + 25%)` adds both halves), then clamps by `min-width` and
   `max-width`, then `min-height`/`max-height`, each in the `box-sizing` the
   declaration asked for.
4. **The line never gave an image its margins.** `collect_items` pushed an
   `InlineItem` of the image's **content** width, so a margin was not in the pen
   at all. The item is now the **margin box**, as an `inline-block`'s item
   already was, and `layout_as_inline_item` is the one new method: percentages,
   edges and `layout()` for a box that is laid out as one item of a line in a
   formatting context above it (it is the same three calls the private path
   made, made reachable from `collect_items`).
5. **The painter drew the fragment, and the rect was the fragment.** With the
   item now the margin box, the fragment is the margin box (§10.3.2's box, the
   one the line advances over) — but `DrawImageCommand` reads the rectangle it
   is given, so drawing at the fragment would have painted the margin as ink.
   The painter now draws a replaced element at `dimensions.content`, and
   `LayoutTree` writes the element's `getBoundingClientRect` as the fragment
   pushed in by the margin (its border box). Both are the same rule from two
   sides: **the fragment is the margin box, the content box is inside it.**

## The regression this nearly shipped

The first attempt made the fragment the image's **content** box and added a
per-item `advance` so the pen could step over the margin. It moved every
`getBoundingClientRect` right, because the rect was then the fragment, and it
painted the image at (0,0) — the margin was in the pen and nowhere in the box.
The painted test in the suite is what caught it: `ink x: (0,19)` where the
margin said (20,39). The design above is the one where the fragment, the painter
and the rect all read one rectangle.

## Where it is checked

`make suite SUITE=tests/suites/1006-an-image-takes-a-margin-a-percentage-width-and-min-max.cpp`,
15 cases in a 400px block with a well-formed 4x4 black PNG (four scanlines, an
uncompressed filter byte each), plus a pixel test that paints a 20x20 image 20px
in from the top and left and requires its ink at (20,20)-(39,39). Every
expectation is the standard's arithmetic; the two-letters' advance is
**measured** in the suite rather than typed from another machine's font.

On `main`'s tree before this phase it fails **14 of the 15**, with the numbers
the task file records:

```
margin-left:20px;width:20px;height:20px: 0.000000, 20.000000 x 20.000000 != 20.000000, 20.000000 x 20.000000
width:50%: 0.000000, 0.000000 x 20.000000 != 0.000000, 200.000000 x 20.000000
the attribute width="50%": 0.000000, 50.000000 x 20.000000 != 0.000000, 200.000000 x 20.000000
max-width:100px: 0.000000, 300.000000 x 20.000000 != 0.000000, 100.000000 x 20.000000
```

## The whole suite

`make -j2 test` **942 suites** on the merge with main `53da8c9` (938 on this
branch before the merge brought three other agents' suites), all passing. `make render-conformance` **77/78**
pages with the one recorded, `make wpt` **9,570/9,824** with the same 254
listed, `make conformance` **1,973/1,973**, `make js-conformance`
**1,154/1,158**, `make dom-conformance` **678/678**, `make reference-diff`
**34 pages, 293 boxes, 0 disagree**. `make fuzz` needs the sanitizer build,
which is CI's.

## The trial, on pages it did not write

Junco ran two independent pages at this head against `main`, and I re-ran them
here with `tools/watch/try.sh`, main's binary from a worktree at `53da8c9`:

```
box:       312 lines; differ from the browser: main 98, with it 62; mended 36, LOST 0
neighbour: 264 lines; differ from the browser: main 84, with it 74; mended 10, LOST 0
```

46 lines mended, none lost, over images, margins, shares, minima, padding,
border, `box-sizing`, positioning and floats next to inline-blocks, text,
`button`, `input`, `canvas` and `svg`. What still differs is this branch's
pre-existing baseline drift and the one-dimension row below.

## Still open

An image's height is not derived from its width when only one is given with an
aspect ratio to preserve (CSS 2.1 §10.4's "use the intrinsic ratio"): a
`width: 200px` on a 96x96 image is 200 by 96 here, not 200 by 200. The task
file does not measure it, so it is a row of its own. `object-fit` and
`object-position` paint nothing differently yet, and an `<img>` inside a block
whose width is itself a percentage resolves against the block's used width,
which the suite above does not measure.
