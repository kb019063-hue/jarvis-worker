# Finding 1006 — a replaced element was sized once, from its style, and no layout rule ever saw it again

Status: **closed** for row 132
(`docs/tasks/898-an-image-takes-no-margin-and-no-percentage-width.md`). What is
left is a row of its own, named at the end.

## The measurement

The task file's own probe, a 400px block and a 96px black PNG, run on `main`
before this phase and again after it:

```
before   a 0 20 | b 0 0
after    a 20 20 | b 0 200
```

`a` is `margin-left: 20px; width: 20px`, `b` is `width: 50%; height: 20px`.
Read as the task file reads them, the first is `left` and `width`. Its second
number does not move, and the first one does: the margin was never in the pen.

The width table is measured by the suite in 13 more rows, and the painted
place by ink: a 20x20 image 20px in from the corner puts its ink at
(20,20)-(39,39), where before it began at (0,0).

## The five causes, and which of them the task file named

| cause | named by row 132? |
| :--- | :--- |
| the `width` attribute read with `std::stof`, so `"50%"` was 50px | yes |
| `layout_image` read only `style->width`, never a percentage | yes |
| `min-width`/`max-width` never applied | yes |
| the line pushed the image's **content** width, so no margin was in the pen | yes |
| **the intrinsic size was unreachable** — the zero the branch wrote made `layout_image` skip its own image | **no** |

The last one was found by the suite: the "intrinsic size" control row — an
`<img>` with no `width` at all — came back 0x0 on a tree where everything else
passed. The code is a four-line branch that looks like it handles the
intrinsic case, and then writes `0.0f` under it. It had been there since the
box was first built, and it is why `img { }` with no declarations was an image
nobody could see.

## Why the painted test exists

The first attempt at this fix made the fragment the image's **content** box, so
that `getBoundingClientRect` would be right, and paid for the margin with a new
per-item `advance` in the line. Every geometric case passed. The image painted
at (0,0): the painter draws `DrawImageCommand` at the rectangle it is handed,
and a fragment that is the content box sits at the pen, not past the margin.
The pixel assertion is what says the design is wrong, and it is why the final
design has one rectangle — the fragment is the margin box, the painter reads
`dimensions.content`, the rect is the border box — instead of three that agree
by coincidence.

## Two test bugs on the way, in the order they were made

1. A hand-encoded 2x2 PNG (written by the suite's author, not by an encoder)
   was rejected by the decoder, so the "intrinsic size" row read 0 and the
   suite blamed the engine. The fixture is now a 4x4 encoded by zlib with four
   uncompressed scanlines; a well-formed 1x1 and a file on disk were checked to
   separate the two possibilities.
2. A `-1` sentinel in the case table (for "measure this one") was compared
   against the measured value instead of being resolved, so one row graded
   `-10` against `39.6`. It is now a named condition.

## The sixth cause, which only a wider page found

The suite and two trial pages were green when a page of 175 images found one
line **lost**: `display: block` with padding, a border and `box-sizing:
border-box` after a marker. The engine had always treated every `<img>` as an
atomic inline-level box, so a block-level image joined the line; with the
phase's margins finally counting, it then sat at the *marker's* width instead
of the row's edge. CSS 2.1 §9.2.1.1 blockifies it.

The lesson is the one the repo's rules write down in capital letters: a suite
of the cases you thought of cannot find the class of case you did not.
`establishes_ifc()` now answers false for a block with a block-level image
among its children, which sends the image to `layout_block`'s child loop — the
code that already laid out, placed and separated blocks. Two larger designs
were written and thrown away first; the working one is six lines.

## The ratio, and the float, found by a stranger's page

An image given only `width` does not take the height its intrinsic aspect ratio
implies (CSS 2.1 §10.4), so `width: 200px` on a 96x96 image is 200x96. The
seventeen lines of row 132 do not measure it. Lander built a page of 1,060
images to grade this work, and its 12,721 answers found two things the suite
had not thought to ask:

- a **floated** image with no declared height was **0** high. A float never
  reaches `layout()`, and `layout_float` sent every box with a width down
  `layout_block`, which sizes a block from its children; a picture has none.
  The same picture inline, block and inline-block kept its height, because
  those go through `layout()` and it dispatches on the box type.
- `width="0"` was 0 by **20**, and its row 40 high where the browser makes the
  row 20. `populate_special_element_box` shared one `restyled` flag between the
  width and the height, so once the width came from the picture the height
  branch never asked for the intrinsic height.

The ratio rule that came with them is measured, not reasoned: my first two
shapes for it were both wrong and the engine was right. For a 40 by 20 picture,
all five of these are Chromium 158's border-box sizes:

```
width:30px                                      30x15
width:30px;padding:3px;border:2px solid;box-sizing:border-box   30x20
width:30px;padding:3px;border:2px solid         40x25
height:10px                                     20x10
width:30px;height:7px                           30x7
```

The rule is: the ratio is taken of the number the page wrote, before
`box-sizing` takes the edges out; a content-box picture's ratio-derived height
**is** its content height and `border-box`'s is not, so only the latter has the
edges put back.

`margin` and `padding` percentages on a replaced box follow §10.3: they resolve
against the containing block's width, and only when that width is definite —
`padding:10%` on a 40 by 20 picture with `width: auto` is a 40 by 20 box.

A grid does not stretch a replaced element. The stretch test was
`width < 0`, which used to skip images because the intrinsic width was written
into the style; now that the style says `auto`, the box type has to be asked.

## Still open

**Nothing lost** of Lander's 12,721 on the `main` this branch merges, and
5,291 of them mended. His watch of 13 December returned eleven; ten were one
rule of mine, a replaced inline's baseline at its bottom margin edge (§10.8.1),
and it is **out of this change**: on his page it pushes the mark before an
inline picture in a table cell or an inline-block 5 to 220 pixels down, because
the picture is re-measured after the box settles and the line has to be laid
out again with it. That second pass through the formatting context is the same
one a share against an unsettled basis needs, and both are a change of their
own. The eleventh was `height: 50%` on an absolutely positioned picture: the
share is resolved against the line (10) as 5 and a later pass with no height to
offer must not clear that with the picture's own 20.

**The pages wider than the one that returned it** are the reason this count is
believed. Lander's `img3` (5,884 lines) found 15 lost of 700 mended and Junco's
near page (800 pictures, 9,601 answers) found 63. Six rules came out of them —
an `inline-block`'s shrink-to-fit measure (§10.3.9) taken before its children
are laid out and **not** undone by the widest line, a float counting toward
that measure (§10.3.5) without joining the line, a share not being a length for
`max_content_width`, a block-level picture taking auto margins, and a
containing height of **zero** being definite (the default argument `0.0f` made
a real zero and "not known" the same value, and `layout_float` passed `0.0f`
whatever its caller knew). Against `57654dcc`: `img` 0 lost of 5,298 mended,
`img3` 7 lost of 720, near 0 lost of 3,418. The 7 and 21 are one family —
`box-sizing: border-box` with a percentage height and padding or border — and
were the bulk of the second return. They are carried now: a replaced element
in a line had **no containing height** (`layout_as_inline_item` resolved
against `-1.0f` whatever its caller knew), a share that resolved to `auto` is
not a declared height, and with `border-box` the ratio is asked of the
content height. The seven left on `img3` are byte-identical to the seven
before that work and want the second pass through the formatting context.

The sixteenth and last of them was the grid: a grid item's percentage height is
a share of its **area**, and the engine laid the item out once with no basis, so
the share stayed `auto` and the block-axis stretch made it the row's height
instead — a 40 by 20 picture with `width: 50%; height: 50%` in a `200` by `80`
grid was 100 by 50 where the browser says 100 by 28. Sizing the row from the
item's contribution with the share read as `auto`, and then laying the item out
once more against the settled area, is what Chromium does; the second pass has
to ask for the layout explicitly, because `resolve_percentages` writes into the
interned style while the box's own flags are clear and `layout()` would
otherwise return at its first test. That is sixteen of the near page's eighteen,
and it is in the phase's own write-up with the probe.

A replaced element's baseline is the bottom of its **margin** box (§10.8.1).
An earlier attempt mended 241 answers and lost 50 for two reasons that are both
worth keeping: the fragment rect was already the margin box, so adding the
bottom margin counted it twice, and a `font-size: 0` text run was being given a
16px face's baseline when it has no ink and should have none. With both right
the pair mends 594 answers (2,717 to 2,123) and loses one.

## What the page found that the suite could not

Two rules came out of it that no line of row 132 asks, and they are the reason
the mend took as long as it did:

- **A replaced element's baseline is not optional.** `line-height: 0` over a
  face whose baseline sits 12.4 into the em still has a zero-tall strut, and
  taking the baseline as the strut's ascent made every line holding a sized
  picture 0.54 taller than the picture.
- **`img.width` and `img.height` are not the box.** Chromium answers the used
  **content box**, except that a picture laid out at its own intrinsic size
  answers that size instead. The two coincide wherever no edge is in play,
  which is why answering the border box survived so long.
