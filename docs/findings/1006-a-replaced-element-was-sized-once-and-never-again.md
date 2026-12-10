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

## Still open

An image given only `width` does not take the height its intrinsic aspect ratio
implies (CSS 2.1 §10.4), so `width: 200px` on a 96x96 image is 200x96 here.
That is a row of its own: it needs the ratio carried through the replaced-box
sizing, and none of the seventeen lines of row 132 measures it.
