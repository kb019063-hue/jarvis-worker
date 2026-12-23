# A range's rect is measured in the face the page asked for

**Phase 1372.** `Range.getClientRects()` answered an empty array and
`Range.getBoundingClientRect()` an empty `DOMRect` — the two methods existed,
were wired, and returned nothing, so a selection highlight, a scroll-into-view of
a range and a page's own measurement of a selection all read a range as
zero-sized. They now answer CSSOM View §4: the range's contents as rectangles in
viewport coordinates, one per text fragment per line clipped to the range's own
offsets, an element the range holds whole as its border box, and a collapsed
range as the one zero-wide rect a caret stands in. The measurement is taken in
the face the page asked for — `font-stretch` included — so the rect agrees with
the line layout drew.

Row: [`ROADMAP.md`](../../ROADMAP.md) Tier 1 row 1, whose **Still open** clause
said "CSS `font-stretch` face selection done (Phase 1325) …" and left the
`Selection`-side consumer of the computed value open: the text metrics
`src/js/DomTraversalBindings.cpp` computes for a range called
`measure_text(text, size, weight, family, italic)` — five arguments, so the
width class defaulted to `5`, the normal one. Task:
[`docs/tasks/1325-a-range-rect-is-measured-at-the-normal-width.md`](../tasks/1325-a-range-rect-is-measured-at-the-normal-width.md).
Finding: [1372](../findings/1372-the-range-asked-for-the-normal-face.md).

## What was wrong

Two things, one old and one new.

**The methods were stubs.** Both were registered at the bottom of
`setup_range`: `getBoundingClientRect` constructed a bare `DOMRect` and
`getClientRects` returned `JsValue::make_array()`. Nothing measured anything.
`Selection.getRangeAt(0).getBoundingClientRect()` took the same path, so a page
that wanted to place a toolbar over its own selection had no rectangle to place
it at.

**The measurement asked for the normal width.** Phase 1325 carried
`font-stretch` from the cascade through face selection, layout and paint, so a
run is measured and drawn in the condensed or expanded face the page asked for.
The six `measure_text` calls in `DomTraversalBindings.cpp` that build the caret
geometry — the per-fragment columns a caret is mapped onto (`line_points`), and
the x a caret stands at on a fragment whose bidi direction was turned
(`caret_x`) — were not part of that pass. They passed five arguments, so the
width class was `5` and the **normal** face was asked for; a caret moving by
line over a condensed run was mapped onto columns the line does not have.

## What changed

`src/js/DomTraversalBindings.cpp`, all of it inside the paragraph machinery the
file already had (the `sel_modify` namespace that owns `Ctx`):

- `Ctx::text_box(frag)` — a fragment's glyph box: the face's own ascent and
  descent, each rounded to the whole pixel Chromium's face metrics are, standing
  in the line by half of the leading (Phase 1198's rounding rule, Phase 1212's
  inline-box rule). A 20px face in a 30px line is `y 5, height 20`; DejaVu Sans
  Mono at 20px is 19+5 = 24 and stands at y 0 of its 24px line.
- `Ctx::piece_x(piece, frag, offset)` — the x of a boundary inside a fragment,
  measured in that fragment's own style (`font-family`, `font-weight`,
  `font-style`, and now `font_width_class()`) and, for a fragment the bidi
  algorithm turned round, from the fragment's right edge.
- `Ctx::caret_rect_at(point)` — the zero-width rect a caret stands in.
- `Ctx::range_rects(a, b, trailing_caret)` — the list: a piece per text fragment
  per line, clipped to the range's offsets, merging the same node's adjacent
  pieces on one line (`for_each_piece` walks a rewritten line's visual order,
  a plain line's pieces in text order); ranges the page put across blocks come
  out in tree order.
- `Ctx::range_viewport_rects(realm, state, trailing_caret)` — the same list in
  viewport coordinates: the document's scroll and every ancestor element's
  (`scroll_offsets_of`, Phase 1355's rule, shared rather than re-derived).
- the wiring: `Range.getClientRects` answers the list, `Range.getBoundingClientRect`
  its union.

`trailing_caret` is the one asymmetry between the two methods. A range whose end
covers no text earns a zero-width rect at its end: `getClientRects()` lists it,
`getBoundingClientRect()` does not — Chromium 158 answers a rect list ending
`0,63,0,24` whose union stops at the previous line's bottom. It is a flag on one
function, not a second implementation, so the two cannot drift.

The six `measure_text` sites now pass `style->font_width_class()`, which closes
the task's **Still open** clause.

`tests/computed/1372-range-rects.html` and `.js` are the oracle page: thirteen
cases (in-line, suffix, wrapped, cross-span, wholly-contained element, element
boundaries, empty element, detached tree, collapsed carets, `scrollTop`, RTL,
four-rect multi-block), every number rounded to the whole pixel a reader would
see, because the engine's DejaVu metrics are hundredths of a pixel where
Chromium's are whole ones.

`tests/suites/1372-a-range-rect-is-measured-in-the-face-the-page-asked-for.cpp`
is the suite: the patched faces give a rect that cannot coincide across faces
(26/30/34 px a glyph at 20px), and the rest of the suite asserts relations
(counts, order, a difference, an equality between two rects) so it holds on
whatever face the host has.

## Verification

- `tools/watch/chrome.sh tests/computed/1372-range-rects.html tests/computed/1372-range-rects.js`
  against `build/litebird --run-script …`: **byte-identical**, all thirteen cases,
  including the four-rect cross-span case (`0,3,800,57` union), the trailing
  `0,63,0,24` in the list and not in the union, and the RTL runs
  (`115.703,96,36.125,24`).
- The patched-face suite: `0,5,104,20` (condensed), `0,35,120,20` (normal),
  `0,65,136,20` (expanded) — the span's own width in each face, in the face's
  own box, `# 20` the span's border-box height.
- `Selection.modify`'s line motion over a two-face paragraph (condensed then
  expanded, wrapping at 200px) lands the caret at the second glyph of the
  expanded line: `104,136,30,true,2`, Chromium 158's answer. With the six
  `measure_text` sites reverted it answers `3`, which is what the normal width
  measures.
- `./build/test_suite`: exit 0, 1203 cases passed, 0 failed.

**Bite proof.** Restoring either stub fails the first checks; returning
`getBoundingClientRect`'s union with the trailing caret in it fails the
four-rect case's union; measuring `text_box` from the fragment's rect height
instead of the face's metrics fails the `y 5, height 20` checks; dropping
`font_width_class()` from `text_box`/`piece_x` answers the host's face for all
three spans; and reverting the six `measure_text` sites answers `3` for the
caret motion. Each was run before the change was written down.

## Still open

- A range's rect and an element's rect are rounded per rect, not through one
  shared layout→viewport transform; a `zoom` and a scroll on the same ancestor
  are composed in `scroll_offsets_of` alone.
- Chromium emits a separate rect where two fragments of one text node meet on
  one line; this engine merges them, which the computed page documents.
- `DomStyleBindings.cpp`'s `measureText` for a hidden element takes a
  canvas-shaped `font` string and is a separate question: canvas has had its own
  `fontStretch` since Phase 902 and already passes it.
