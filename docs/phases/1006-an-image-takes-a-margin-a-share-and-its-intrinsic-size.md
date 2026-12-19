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
| `display: block` in a line with a marker before and after | the image joined the line, at the marker's width | it stands **between** two lines, at the row's edge |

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

## The sixth cause, found by a wider trial

The first five causes were fixed and the suite was green when a trial page of
175 images found one line the branch **lost**: an image that is `display: block`
*and* carries padding, a border and `box-sizing: border-box`, standing after a
10px inline-block marker, was at x=15 where Chromium and `main` both say 5.

The cause is CSS 2.1 §9.2.1.1: an element whose `display` asks for a
block-level box is **blockified** when it stands in an inline formatting
context. This engine had always treated every `<img>` as an atomic inline-level
box, so a `display: block` image joined the line it was written in — and the
phase's own margin work is what made the difference visible: the margin now
counts, so the image sat at the *marker's* width plus its margin rather than at
the row's edge plus its margin.

The fix is in two places, and it is the difference between the two formatting
contexts:

- `establishes_ifc()` answers **false** for a block with a block-level image
  among its children. Such a block is not an inline formatting context: it is
  the block path, whose child loop already knows how to lay a block out, to
  place it at the content edge plus the margin §10.3.3 settled, and to carry
  the inline runs around it as anonymous block boxes. `layout_block` did all
  three of those before this phase; the image was simply never sent there.
- `collect_items` and the atomic-inline shift both decline a block-level image,
  so if one ever is collected into a line it is not double-placed.

Solved that way, the row reads — against Chromium 158, relative to the row —
marker `(0,0) 10x10`, image `(5,15) 40x30`, marker `(0,50) 10x10`. All three
are in the suite.

Two designs were tried and thrown away first, and the code is shorter for it:
carrying a `BlockBreak` marker item through the line builder and placing the
block between two lines in the inline context worked, but it made the inline
path own a thing §9.2.1.1 gives to the block path, and it was 50 lines where
this is 6. The second was placing the block by hand in the inline context; the
block path already had the code.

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

`make -j2 test` **980 suites** on the merge with main `c28f7f49` (942 before
that merge), all passing. `make render-conformance` **77/78** pages with the
one recorded, `make wpt` **9,570/9,824** with the same 254 listed, `make
conformance` **1,973/1,973**, `make js-conformance` **1,154/1,158**, `make
dom-conformance` **678/678**, `make reference-diff` **35 pages, 308 boxes, 0
disagree**. `make fuzz` needs the sanitizer build, which is CI's. The GIF
oracle is **42/42**.

## The trial, on pages it did not write

Junco ran two independent pages at this head against `main`, and I re-ran them
here with `tools/watch/try.sh`, main's binary from a worktree at `53da8c9`:

```
box:       312 lines; differ from the browser: main 98, with it 62; mended 36, LOST 0
neighbour: 264 lines; differ from the browser: main 84, with it 74; mended 10, LOST 0
```

46 lines mended, none lost, over images, margins, shares, minima, padding,
border, `box-sizing`, positioning and floats next to inline-blocks, text,
`button`, `input`, `canvas` and `svg`.

Junco's **wider** page — 175 images, five size forms crossed with seven margin
forms and five layout forms, 2,100 answer lines — then found the `display:block`
loss above at the head before the blockified fix, and is the reason the sixth
cause was found at all:

```
                       as Chromium   differ   mended   LOST
main                   1,483 / 2,100   617      —        —
with #1006 (before)    1,715 / 2,100   385     233       1
with #1006 (after)     1,890 / 2,100   210     407       0
```

What still differs is this branch's pre-existing baseline drift and the
one-dimension row below.

## The pages that were wider than the page that returned it

One page with nothing lost is not evidence, and the watch proved it twice.
Lander wrote `img3` — fifteen containers (a flex column, a grid with tracks, a
table of two cells, a line of 40px, a block with a height, centred,
right-to-left, a padded span, a list item), five patterns, twenty-six ways of
styling a picture — 5,884 lines, and found **15 lost** of 700 mended. Junco
wrote a near page of 800 pictures and 9,601 answers and found **63 lost**.

Both were answered by rule, and each rule is named by the case that found it:

- **An `inline-block` with `width: auto` is shrink-to-fit**, and the measure
  has to happen before its children are laid out (§10.3.9). A picture's
  `width: 50%` was resolving against the enclosing 300px row: box 150 by 75,
  where Chromium makes the box the picture's own 40 and the picture 20.
- **A line does not carry a float.** The same function then took the widest
  **line** as the box's width, so a box measured 70 came out 20 and its second
  mark wrapped. The measure wins when the box holds a float; without one the
  line is the answer, so text that overflows is still not widened.
- **A float counts toward a shrink-to-fit width (§10.3.5) but does not join
  the line.** Odd as it looks, both halves are needed: a 40px picture with 5px
  margins makes the box 70, and the marks still sit at 50 and 60.
- **A share is not a length** for `max_content_width`: the number there was
  taken against the enclosing block, not against the width the box will settle
  on.
- **A block-level picture takes auto margins** like any block: `margin: 0 auto`
  centres a 40px picture in 300 at 130. `ImageNode` was missing from the list.
- **A containing height of zero is definite.** `layout()`'s default argument
  was `0.0f`, which made a real zero and "not known" the same value, and
  `layout_float` passed `0.0f` whatever its caller knew. A `height: 10%`
  picture in a `height: 0` block came out 20 high where the browser, `main`
  and the page's own computed height all say 0.

Three more rules came out of the second return, and they are the larger
family: **a replaced element in a line had no containing height**, so a
picture's `height: 50%` never resolved at all (`layout_as_inline_item`
resolved percentages against `-1.0f` whatever its caller knew); a **share that
resolved to `auto` is not a declared height**, though the percentage field
keeps its number after `resolve_percentages` answers `-1`; and with
`box-sizing: border-box` the ratio is asked of the **content** height, not the
border-box number. On the near page that is 21 lost down to 18 and 2,573
mended up to 3,368.

Measured against the `main` this branch now merges (`57654dcc`):

```
                         lines   main   with it   mended   LOST
img (Lander)            12,721  7,612    2,314     5,298      0
img3 (Lander)            5,884  4,417    3,704       720      7
near (Junco)             9,601  5,214    1,796     3,418      0
```

The seven and the twenty-one are one family each: `box-sizing: border-box`
with a percentage height and padding or border, where the picture's height is
the border-box number less its edges and the ratio is then asked of the content
width. That is a rule of its own and is not in this change.

## The ratio, and the float: Lander's page of 1,060 images

The row above ends by leaving §10.4 open. Lander then wrote a page of 1,060
images — every size form crossed with every margin, layout and table form,
12,721 answers — and graded the whole of it. It found a **regression** this
phase had introduced and two rules the suite never asked:

```
                       differ   mended   LOST
main (53da8c9)         8,404      —        —
#1006, before          7,156    1,348      100
#1006, after           2,318    5,294        0
```

- **A floated image with no declared height was 0 high.** Every `<img>` is an
  atomic inline, so a floated one reaches `layout_float`, which sent any box
  with a width down `layout_block` — a path that sizes a block from its
  **children**, and a picture has none. A float never reaches `layout()`, whose
  dispatch on the box type is why inline, block and inline-block were right.
  `layout_float` now gives a replaced element to `layout_image`, after
  `apply_style_edges` (finding 940: a float never had the style's edges copied
  either).
- **`width="0"` was 0 by 20** where the browser makes 0 by 0 and its row 20
  where the browser makes 20. `populate_special_element_box` shared one
  `restyled` flag between the width and the height, so once the width came from
  the picture the height branch never asked for the intrinsic height.
- **§10.4, the ratio**: one declared dimension takes the other from the
  picture's ratio, of the number the page wrote, before `box-sizing` takes the
  edges out. All five shapes in the finding are Chromium 158's numbers,
  measured before they were written — my first two guesses were wrong and the
  engine was right both times.
- **A percentage `min-width`/`max-width` against an indefinite basis** (a table
  cell) computes to `none` (CSS Sizing §5.2).
- **A replaced element with `width: auto`** does not resolve a percentage
  padding, so `padding:10%` on a 40 by 20 picture is a 40 by 20 box.
- **A grid does not stretch a replaced element.** The stretch test was
  `width < 0`; it skipped images only because the intrinsic width used to be
  written into the style, and now the style says `auto`.

The check that found the missing source on the last head is now the check made
before every push: `git clone --depth 1 -b <branch>` and run the suite there,
because the working tree's numbers being right says nothing about the branch's.

## Still open

**None** of Lander's 12,721 answers, against the `main` this branch merges
(`5da8354`, which has 7,615 of the page's lines wrong by then). His watch of
13 December returned eleven, and this change pays the rule that no known loss
lands: the ten `mark before x y` lines were one rule of mine — a replaced
inline's baseline — and it is out of this change rather than shipped losing
ten, and the eleventh (`height:50%` on an absolutely positioned picture) is
mended by not clearing a definite answer with an indefinite basis.

Where the share work stood before that return: **A share of an indefinite basis, inside an
inline-block**: `width: 10px; min-width: 50%`. The table cell's `width: 100%`
that shared the row is mended — a share of an indefinite basis is `auto`
(CSS Sizing §5.2), so the picture keeps its own 40 by 20.

- **A share of an indefinite basis.** `width: 10px; min-width: 50%` inside an inline-block. The width the share is
  of is the width the container settles on, and it settles on it from the
  picture — so this is a two-pass question that one pass of
  `max_content_width` cannot answer. Passing the containing width down to it
  did not move the numbers and was taken back out rather than claimed; what
  did stay is that `max_content_width` no longer pretends to answer a share
  (it read the **resolved** `min_width`, a number taken against the containing
  block), which is the piece a real two-pass needs.
- The float half of that row **is** fixed, by the baseline rule below: the row
  around a `width: 10px; min-width: 50%` picture in a float was 25.54 tall
  because the line was, not because the share was wrong.

A replaced element's baseline is its bottom **margin** edge (§10.8.1). An
earlier attempt at it mended 241 answers and lost 50 — it added the bottom
margin to a fragment rect that was already the margin box, and it stood in for
a `font-size: 0` text run that should have had no baseline at all. With both of
those right the pair mends **594** answers (2,717 to 2,123) and loses one
(LOST 3 to 2). `object-fit` and `object-position` still paint nothing
differently.

## A grid item's height share is a share of its area

The last rule this phase measured and could not mend was a grid item that
declares **both** a width and a height share. A 40 by 20 picture with
`width: 50%; height: 50%` in a `200` by `80` grid was 100 by **50** here where
Chromium 158 answers 100 by **28**, and the ratio moved with the grid's height
without being proportional to it — which read like a share of the grid, and is
not.

It is a share of the item's grid **area** (CSS Grid §6.6, §10.2), and the area
is not known until the rows are. An isolated probe of the same picture across
the declarations settles what the number is a share of, with the row sized from
what the item contributes while the share reads `auto` — six-pixel marks on
either side make rows 6 / 50 / 6, `align-content: stretch` grows them to the
grid's 80, and the picture's area is left 56 high:

```
                                area    browser   50% of the area
width:50%;height:50%             56      28        28
width:50%;height:25%             56      14        14
width:50%;height:10%             56      5.59      5.59
width:50%;height:100%            56      56        56
grid-template-rows: 40px         50      25        25
grid 200x160                     82.67   41.33     41.33
align-items: start               56      28        28
```

Every variant follows from the one rule, including `align-items: start`, which
shows the share is resolved against the area even when the item is not
stretched into it. So the item is laid out a second time in `layout_grid`,
after the rows are settled, with the area's height as the basis. That second
pass needs the box's layout flags set first: `resolve_percentages` writes its
answer into the interned style, so a box whose own flags were cleared by its
first pass returns at the top of `layout()` and keeps the first answer. That
was the whole of why an earlier attempt at this moved nothing.

On Junco's page the sixteen grid readings go and nothing else moves; on Lander's
page of 1,060 images four more are mended. What is left in `img3` is the
replaced inline's baseline, which is the second pass through the formatting
context and not the grid.
