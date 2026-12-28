# An image given one dimension does not take the other from its picture: `<img width="30">` of a picture 40 by 20 is 30 by 20 where the browser has 30 by 15; `naturalWidth` and `naturalHeight` are 0; its computed `width` and `height` are `auto`; and a block image with `auto` margins is not centred

**Status, Phase 1227 (finding 1227):** on `b04dd268` the rectangles of all eight sizings, `naturalWidth`
and `naturalHeight`, and the picture's centring already hold against Chromium 158 (the table below is out of
date on those). Phase 1227 makes an inline picture's computed `width` and `height` its used size, and an
image's `auto` horizontal margin read back as the length (80px in a block, 0px inline or floated). **Status,
Phase 1291 (finding 1291):** what that left is done — a flex item's `auto` margins split the line's
free space and its cross axis's (the item is centred where it sat at `x=0`; the row's 80px picture reads 120
as the browser has it), an absolutely positioned picture's §10.3.7 margins are solved and stored, and a used
`auto` margin reads back as its length for any box and any side: a block `div` has `80px` where it read
`auto` (its vertical one `0px`), and a plain inline `span`'s keeps the keyword as Chromium reads it. Still
open, and not asserted: a picture whose cross size the line stretches with no auto margin beside it takes
its other size from the ratio before any margin is split. The 1,060-picture page below was not regenerated.
Phases:
docs/phases/1227-an-image-given-one-dimension-takes-the-other-from-its-picture.md,
docs/phases/1291-the-auto-margins-of-a-flex-item-and-an-absolute-box-are-never-split.md.


Found by the landing session on 10 December 2026, when it tried #1006 (an
image takes a margin, a share, and its intrinsic size; Woodcock) beside
Junco's watch. All of it is older than #1006 and is the same with it and
without it; #1006 went back that hour for something else (a floated image
0 high), and the first of these four is the "still open" of its own task
file (`docs/tasks/898-an-image-takes-no-margin-and-no-percentage-width.md`),
whose row #1006 strikes.

A picture of 40 by 20 (a PNG the engine decodes), each `<img>` alone in a
block 200 wide, `body { font-size: 0; line-height: 0 }`:

| the image | read | Chromium 158 | `main` `a65a8f5` |
| :--- | :--- | :--- | :--- |
| `<img>` | `naturalWidth`, `naturalHeight` | `40`, `20` | `0`, `0` |
| `<img>` | computed `width`, `height` | `40px`, `20px` | `auto`, `auto` |
| `<img width="30">` | `getBoundingClientRect()` width by height | 30 by 15 | 30 by 20 |
| `<img style="height:30px">` | the same | 60 by 30 | 40 by 30 |
| `<img style="width:50%">` | the same | 100 by 50 | 0 by 20 (100 by 20 with #1006) |
| `<img style="max-width:20px">` | the same | 20 by 10 | 40 by 20 (20 by 20 with #1006) |
| `<img style="display:block;margin-left:auto;margin-right:auto">` | its left edge in the block; computed `margin-left` | 80; `80px` | 0; `auto` |
| `<img>` in a `display:flex` block | computed `display` | `block` | `inline` |

1. **The proportion.** A replaced element with one dimension given takes
   the other from its picture's ratio (and a `max-width` that narrows it
   lowers it too). Here the other dimension stays the picture's own.
2. **`naturalWidth` and `naturalHeight`** are 0 for a picture that is
   decoded and painted at its own size.
3. **The computed `width` and `height`** of an image are the declared
   value or `auto`, where the browser gives the used length, as this
   engine does for a `div`.
4. **A block image with `auto` margins** stays at the left edge, and its
   computed `margin-left` is `auto` where the browser gives the used 80px.
   (An image that is a flex item computes `display: inline`; the browser
   blockifies it.)

**The page that found it.** 1,060 images, generated: twenty-eight ways of
sizing an image (the `width` and `height` attributes, declarations,
percentages, `calc()`, `min-` and `max-`), nine boxes around it, eight
displays, eight containers, and three pictures (40 by 20, 4 by 4, none),
twelve answers each: 12,721 lines, of which 8,404 differ from the browser
on `main` and 7,156 with #1006. Of those 7,156: `naturalWidth` and
`naturalHeight` in 1,006 (every image that has a picture), the image's
size in 810 lines of its rectangle, 810 of `offsetWidth` and
`offsetHeight` and 836 of `img.width` and `img.height`, its computed
`height` in 798 and `width` in 441, its computed `margin-left` in 112 and
`display` in 74; the rest is where the image and what stands beside it
are put. The generator is in the note in #1006 of 10 December (03:33
UTC).

Done is: the table reads as the browser's column, with a suite that holds
it, and the page above (or a wider one) loses no line that `main` has
right. `tools/watch/try.sh` runs such a page three ways; cut its cases to
one thing each (`tools/watch/compare.py` says why).
