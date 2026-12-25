# The range's rectangles answer the browser at the hundredth, and the fold mends four

**Phase 1387, [finding 1387](../findings/1387-four-rect-semantics-the-fold-found-and-mended.md).**
The row "A non-empty `Range` has no client rectangles or bounding box"
([task](../tasks/1346-range-rectangles-return-empty-geometry.md)): both stubs
answered an empty list and a zero box for every range. This claim measured the
task's whole list first and wrote its own implementation; Phase
[1372](1372-a-range-rect-is-measured-in-the-face-the-page-asked-for.md) —
racing the same task — landed its own first, struck the row, and carried the
feature. The fold kept `main`'s implementation, and what the claim had that
the landing did not stayed: the wider probe page, and four mends the wider
page found in the landed answer.

## What happened

The claim's probes (single and mixed inline fragments, a wrapped line, a line
break, collapsed double spaces, a centered line, a collapsed caret, a range
whose only content is a br, fixed-width wrapping, an inline-block, an empty
span, sub-word bounds, nested styled inlines, a padded inline) decided
semantics the code then followed. Phase 1372's thirteen-case page and this
claim's twenty-one-answer page agree with the browser on their common ground;
on four behaviors the wider page covered, the landed implementation answered
something Chromium 158.0.8127.0 does not, and this phase mends the
implementation to the browser:

- **Rect edges are LayoutUnits.** A rect's left edge floors to 1/64 px and its
  right edge ceils, a zero-width one keeping its x on the nearest unit (the
  `cd` of `abcd`, a range from offset 1, is 19.28 wide — 28.91 − 9.63 — where
  the whole node's rect of the same two letters is 19.27).
- **A `br` the range holds whole answers the caret just before it** — the end
  of the line it ends — including a range whose boundaries sit on the br's own
  edges (`ab<br>cd` from after `ab` to before `cd`: `19.27,95 0x19`), which
  the landed code answered with nothing at all.
- **A gap the line collapses away joins one node's slices on one line**: the
  second space of `ab  cd` belongs to no fragment, and the browser answers one
  48.17-wide rect where splitting at the gap answers 28.9 and 19.27.
  Phase 1372's own seam deviation — Chromium splits where two rendered
  fragments of one node meet — is untouched; the two rules compose.
- **Only the outermost covered inline of a chain shows its box**: in
  `<b><i>xy</i></b>` wholly covered the browser answers the b's box and the
  text's, no i's box of its own, where the landed code emitted both boxes.

## What changed

- **`src/js/DomTraversalBindings.cpp`**, inside Phase 1372's machinery: the
  snap in `range_viewport_rects` (both methods and the union read snapped
  rects); the br's caret and the outermost-covered-inline rule in the
  element walk of `Ctx::range_rects`; the collapsed-gap join in the run
  merge. `Ctx` records which elements hold inline boxes (`inline_nodes`, one
  walk over the layout root) so the walk can tell a styled inline from a
  block without re-resolving styles.
- **`tests/suites/1387-range-client-rectangles.cpp`**: the row's wider page,
  twenty-one answers pinned — every one Chromium 158.0.8127.0's own, measured
  beside the file (`tools/watch/chrome.sh`) and answered by the engine to the
  hundredth of a pixel: the partial and full single node, the mixed `<b>` and
  tail (the range around the `b`, inside it, and on its edges), the wrapped
  line's two rects and its full three, the br's three and the br-edges caret,
  the merged collapsed-space line, the inline-block and its union, the
  collapsed caret, the range across two blocks, the centered line, the nested
  `<b><i>` pair, the padded `b`, and the unions of the mixed, wrapped,
  cross-block and padded ranges.
- The probes, kept beside this phase ([probe-1387](../probe-1387/)): the
  single and mixed fragment pages, the wrap, atomic and empty page, the
  element-box pages that pinned the outermost-covered-inline rule, and the
  suite's page.

## The measurements

- **The suite's page** (twenty-one answers): the browser's, the mended
  engine's — identical to the hundredth, live-measured on this head.
- **Phase 1372's oracle** (`tests/computed/1372-range-rects`): byte-identical
  to the browser still, all thirteen cases — the mends change none of the
  answers the landing measured.
- **The battery**, on this head: the whole suite list, all 1,238 pass (both
  range-rect suites in it); the cross-origin suite, 114 checks, 0 failures.
- **Time**: the snap is four float ops a rect; the br and the outermost rule
  are boundary compares on the walk the landing already does; nothing to
  measure beyond what the fold already pays for.

## What is still open

- Phase 1372's seam deviation stands where its task file records it: Chromium
  emits a separate rect where two rendered fragments of one text node meet on
  one line and this engine merges them — the merge this phase adds covers the
  collapsed-gap direction only.
