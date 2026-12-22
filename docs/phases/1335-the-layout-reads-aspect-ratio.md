# The layout reads `aspect-ratio`

**Phase 1335, [finding 1335](../findings/1335-the-layout-sized-a-ratio-box-as-if-the-property-were-not-there.md).**
The row "The layout never reads `aspect-ratio`: a box with a definite width
takes no height from its ratio"
([task](../tasks/1267-the-layout-never-reads-aspect-ratio.md)).

## What was wrong

Nothing in the layout named the property. Phase 1267 gave `aspect-ratio` its
grammar and the read-back its answers; the cascade stored no ratio anywhere,
so a box was laid out as if the declaration were not there: nine of the
fifteen probe answers differed from Chromium 158.0.8127.0 (the finding
holds the table). The task's measure-first list was measured whole in the
browser before any code was written.

## What changed

- **`include/litebird/css/StyleResolver.hpp`**, `ComputedStyle`: four fields
  for the ratio — `aspect_ratio_w` and `aspect_ratio_h`, and the flags that
  say whether the value names a `<ratio>` and whether it names `auto`
  (CSS Sizing 4 §5.1 is `auto || <ratio>`, and the two are independent).
  The defaults are `auto`'s, so a page that never writes the property lays
  out as it did.
- **`src/css/StyleResolver.cpp`**, `apply_longhand`: the `aspect-ratio`
  branch parses the value — `auto`, one number (a ratio of it to one), two
  around a `/` in any spacing, either order with `auto` — and stores the
  fields. A token the grammar does not name (`calc(...)`, a percentage, a
  length) leaves the fields as the earlier winning declaration wrote them,
  the way a dropped declaration leaves what it lost to; the read-back path
  keeps its own answers (Phase 1267), and the computed `aspectRatio` strings
  below are the browser's untouched.
- **`src/layout/LayoutBox.cpp`**, the block road:
  - an auto block size with a ratio takes its height from the used width —
    the declared 200, the fill of the containing block, or the width the
    min/max-width clamps leave; the ratio follows `box-sizing`, so with
    `border-box` the ratio is taken of the border box and the edges come out
    of the answer (`box-sizing: border-box; width: 200px; padding: 10px;
    border: 5px; aspect-ratio: 16/9` is 200x112.5, where the content-box
    reading gave 200x30);
  - a definite block size transfers through the ratio to an auto inline
    size (`height: 90px; aspect-ratio: 16/9` is 160 wide, where the fill
    made it 800), for a plain in-flow block — a float, an inline-block, an
    out-of-flow box and a flex or grid item keep the sizes their own roads
    give them;
  - a ratio box neither self-collapses nor collapses through its last child:
    its height is the box's own, where the empty-box collapse made
    `width: 200px; aspect-ratio: 16/9` 0 high;
  - the height is the box's *automatic* height, and float containment still
    grows over it (the browser's `display: flow-root` ratio box around a
    300px float is 300 high) — the growth itself is `main`'s to make work
    for a flow-root box, and the finding says so;
  - the min/max-height clamps apply to the ratio's answer as they do to a
    declared one (`max-height: 50px` is 50, `min-height: 150px` is 150).
- **`src/layout/LayoutBox.cpp`**, the replaced road: the property's ratio is
  the ratio the sizing asks of where the value names one and not `auto` —
  `aspect-ratio: 4/1` on a 120 by 60 picture is 120 by 30 (the width is
  still the picture's own), `aspect-ratio: 4/1` with `width: 200px` is 200
  by 50, both axes declared over-constrain the box and leave the ratio out,
  and `auto 4/1` keeps the picture's own ratio. The road's own subtleties —
  the declared numbers before `box-sizing`, the percentage floor, the table
  cell's indefinite basis — stand as they were; only the two numbers of the
  ratio are substituted.
- **`tests/suites/1335-the-layout-reads-aspect-ratio.cpp`**: twenty answers
  pinned — the fifteen probe boxes, the percentage and the shrink-to-fit
  pair, and the four computed `aspectRatio` read-backs — every one Chromium
  158's own on the suite's exact page, measured beside the file
  (`tools/watch/chrome.sh`). The four pictures stand in the page's markup
  and are displayed `block` in their wrappers: a script-built picture is not
  decoded at measure time in either browser, and the inline line-box descent
  under a picture put the page's `y`s a few pixels apart for a reason that
  is not the ratio's.
- The probes of the claim, kept beside this phase
  ([probe-1335](../probe-1335/)): the row's fifteen-element page, the suite's
  page, the `calc()` and float-containment probes and the two controls that
  isolate what is not this row's.

## The measurements

- **The row's page** (fifteen boxes, above): the nine differing answers
  mend; the six that were the browser's stay so; sizes, `y`s and the
  computed `aspectRatio` strings are the browser's to the tenth on the
  suite's page, in both browsers alike.
- **The battery**, on this tree: the two shards of the one suite list —
  950 suites before this suite's name and 220 from it on — all 1,170 pass;
  the cross-origin suite, 114 checks, 0 failures.
- **Time**: even. 10 alternating loads per binary of 20,000 rounds of
  `Reflect.ownKeys` of a flex container and two `getBoundingClientRect`
  reads measure 331.7 ms against `main`'s binary and 341.0 ms here (medians;
  309.3–372.9 and 311.7–461.6), a ratio of 1.028, inside the bench's 3–5%
  noise floor. The change adds two floats and two bools to `ComputedStyle`
  and branches gated on the flags; a page that never writes `aspect-ratio`
  takes the old roads.

## What is still open

- **`aspect-ratio: calc(16/9)` lays out as `auto`** (200x0 where the browser
  applies the calculation and answers 112.5): the layout does not resolve
  the folded `calc()` the read-back keeps. The task's "Still open" keeps it.
- A `flow-root` box's auto height does not grow to its floats (0 where the
  browser answers 300; the definite-height control is 10 on both sides) —
  the fault that keeps a ratio's flow-root box holding a float unpinnable
  here. It has its own row, under the row it is akin to.
- An `auto <ratio>` on a picture with no intrinsic size to prefer is not
  probed here and stands as the road leaves it.
