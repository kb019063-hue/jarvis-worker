# A `Range` answers its client rectangles and its bounding box

**Phase 1387, [finding 1387](../findings/1387-the-rectangles-the-browser-hands-out-and-what-joins-them.md).**
The row "A non-empty `Range` has no client rectangles or bounding box"
([task](../tasks/1346-range-rectangles-return-empty-geometry.md)): both
stubs answered an empty list and a zero box for every range. Phase 1346's
inspection filed the row and fixed the `Selection.modify` caret columns
beside it; this phase implements the rectangles the row asks for, measured
first against Chromium 158.0.8127.0 on the task's whole list — single and
mixed inline fragments, line wrapping, whitespace, and collapsed and empty
ranges.

## What happened

The task's note says measure first, so every shape was probed before any
code was written ([probe-1387](../probe-1387/)): a single text node's
partial and full ranges, a range through a `<b>` and the text after it, a
wrapped line, a line break, collapsed double spaces, a centered line, a
collapsed caret, a range whose only content is a br, fixed-width wrapping
with the spaces kept, an inline-block, an empty span, sub-word range
bounds, nested styled inlines, and a styled inline with padding of its own.
The probes decided the semantics the code then followed — the finding
records them, including the three places the two answers still part ways
and why the suite pins none of those.

## What changed

- **`src/js/DomTraversalBindings.cpp`**: the two stubs now build their
  answer from a shared walk over the `sel_modify::Ctx` layout the
  caret work already builds. The collapsed range is one zero-width rect at
  the caret, as tall as its line. A non-empty range's text rects come from
  the line fragments: one rect per line for each node's covered slice,
  slices of one node on one line merged into one rect even across a gap in
  the fragments the selection still covers, an RTL-rewritten line's pieces
  matched by their carried offsets, and the window over a boundary text
  node taken from the range's own offsets. The box of the outermost styled
  inline the range wholly covers synthesizes from the fragments it shows on
  a line and hands over before its first fragment's rect (the engine gives
  a styled inline's box no fragment of its own; a decorated inline's
  decoration fragment joins the union instead of standing alone). The
  border box of an image or inline-block is its own rect; a `br` wholly
  inside answers a zero-width rect at the end of the line it ends, after
  its line's text. Every rect's edges snap to LayoutUnits — left floors to
  1/64 px, right ceils, a zero-width one keeps its x on the nearest unit —
  and the painted coordinates lose the document's scroll, as the browser's
  are viewport coordinates.
- **`tests/suites/1387-range-client-rectangles.cpp`**: the row's page,
  twenty-one answers pinned — the seventeen rect tables and four bounding
  unions of [probe-1387/suite.html](../probe-1387/suite.html), every one
  Chromium 158.0.8127.0's own, measured beside the file
  (`tools/watch/chrome.sh`) and answered by the engine to the hundredth of
  a pixel: the partial and full single node, the mixed `<b>` and tail (the
  range around the `b`, the range inside it, and the one whose boundaries
  sit on the b's edges), the wrapped line's two rects and its full three,
  the br's three and the br-only caret, the merged collapsed-space line,
  the inline-block and its union, the collapsed caret, the range across two
  blocks, the centered line, the nested `<b><i>` pair, the padded `b`,
  and the unions of the mixed, wrapped, cross-block and padded ranges.
- The probes, kept beside this phase ([probe-1387](../probe-1387/)): the
  single and mixed fragment pages, the wrap, atomic and empty page, the
  element-box pages that pinned the outermost-covered-inline rule, and the
  suite's page.

## The measurements

- **The suite's page** (twenty-one answers): the browser's and the
  engine's, identical to the hundredth.
- **rr1/rr2 and the element-box pages**: the browser's, and the engine's
  identical on every case but the three the finding records.
- **The battery**, on this head: the whole suite list, all 1,213 pass,
  including this phase's own.
- **Time**: the text slices measure through the fonts the fragments already
  name, and the probes' pages stay linear — nothing to measure beyond what
  the caret work's context already pays for.

## What is still open

- The three measured disagreements the finding records stand where they
  are: an empty undecorated span's zero-width rect, the width of a
  centered line's rect when the centering offset is not LayoutUnit-exact,
  and an inline picture's baseline-aligned y. None is the rectangles' —
  the first has no fragment to synthesize from, the second and third are
  the layout's own answers, visible the same way through
  `getBoundingClientRect` on an element.
