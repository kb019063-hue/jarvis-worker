# An inline image reads back its used size, and an image's auto margin reads back as its length

**Phase 1227, finding 1227.** Row 92 of the open tasks (`docs/tasks/1026-…md`) asked for four things about
a picture of 40 by 20. Measured against Chromium 158 on `b04dd268` (the base of this branch), two of the
four already hold: the rectangles (`<img width="30">` is 30 by 15, `style="height:30px"` is 60 by 30,
`width:50%` is 100 by 50, `max-width:20px` is 20 by 10, a centred block picture is at 80) and
`naturalWidth`/`naturalHeight` (40 by 20). The row's table is out of date on those. Two did not hold, and
this phase closes them for images:

1. **An inline image's computed `width` and `height` are its used size.** Chromium gives `30px 15px` for
   `width="30"`, `60px 30px` for `height:30px`, `100px 50px` for `width:50%`. This engine gave the declared
   text (`auto`, `50%`) for every inline picture, while a block picture already read its used size.
2. **An image's `auto` horizontal margin reads back as the length.** A block picture centred by
   `margin: auto` reads `80px` and `80px` in Chromium and `auto` here. An inline picture with `auto` margins
   reads `0px`, and so does a floated one. This engine said `auto` for all three.

The rule. A replaced element is atomic: its used width and height are its own, whatever its `display`. Its
margin keyword is resolved as CSS 2.1 §10.3.2 and §10.3.5 say: an `auto` margin of an inline box or a float
is 0, and of a block in normal flow it is what the block container gave it.

**The fix.** `src/js/DomStyleBindings.cpp`:
- `used_content_size` no longer refuses an inline `img` because its box was assembled from line fragments. The
  exclusion it had for non-replaced inline boxes is kept for every other element.
- `used_auto_margin_of_image`, a new helper, answers the `auto` horizontal margin of an `img`: `0` when the
  picture is inline or floated; the distance to its block container's content edge when it is a block in
  normal flow whose parent is a block container with a layout box; and otherwise nothing, so the keyword stays.
- `computed_longhand` calls it for `margin-left` and `margin-right` only when the computed value is `auto`.

The helper reads the computed `display`, `position` and `float`, not the declared text: an unset property
holds no declared text, and the first version that read it found the parent `div` of a picture not `block`
and answered nothing.

**Measured after the fix** (Chromium 158 and `build/litebird`, the probes of `.scratch-1026/`): the
rectangles and the computed `width` and `height` of the eight pictures of `page.html` and `page2.html` are
identical; the inline picture with `auto` margins and the floated one read `0px 0px`; the block picture
reads `80px 80px` and `85px`, identical. The suite `tests/suites/1227-an-image-given-one-dimension-takes-the-other-from-its-picture.cpp`
holds those values, and on `b04dd268` the same probes read `auto` and `auto` for the margins and the
declared text for the inline sizes.

**Not changed, and still open** (named in the task row and its file; measured, not fixed):
- A **flex item** picture with `auto` margins: Chromium centres it (`x=120`, margins `80px`); the engine
  lays it out at `x=0` and reads `auto`. That is a layout defect in the flex container, not a computed-style
  one, and it is not in this phase.
- An **absolutely positioned** picture with `auto` margins and one inset: Chromium reads `0px`; the engine
  reads `auto`.
- A **block `div`** with `margin: 0 auto` reads `auto` where Chromium reads `80px`. This is the general
  case of item 2 and is not the picture's; the helper answers pictures only.
- The 1,060-picture page the task file describes was not regenerated in this phase.

**Checks.** `make -j2 all` builds on this branch; the suite passes alone (`make suite`) and under the
sanitizer build (`make -j2 asan-suite SUITE=…`). The lanes are in the table of this pull request.
