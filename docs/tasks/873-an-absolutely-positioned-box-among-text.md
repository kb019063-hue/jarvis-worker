# An absolutely positioned box among text: an inline one is never painted, a block one breaks its line

Three defects of one place, the inline formatting context that has an
out-of-flow child. Measured on 7 December 2026 by the landing session, `main`
at `966c74d`.

[Phase 940](../phases/940-an-out-of-flow-inline-box-is-blockified.md) fixed the
first two: it kept an out-of-flow inline box in the paint walk and stopped it
from splitting the line. [Phase 1041](../phases/1041-an-out-of-flow-inline-box-takes-its-static-position.md)
records the remaining fix: the inline pass retains a zero-width marker for an
originally inline-level box at its insertion point, and the out-of-flow pass
uses that line position when an inset on that axis is `auto`.

**Scoped status: done in Phase 1041.** The inline pass resolves an inline-level
marker after the line's alignment, bidi placement and float intrusion are known.
It also handles an inline-level out-of-flow child that is the only inline child
when a local or inherited float band reaches its empty line. A block-level
out-of-flow box keeps the existing block-flow static point (or containing-block
fallback in an IFC), instead of being displaced by `text-align`, preceding
inline content, `text-indent` or a float. Explicit insets and the block-flow
static-position path are preserved.

The full Lander-generated page (7,604 cases, 30,417 output lines) now reports
1,452 mended and **LOST 0** against Chromium 158. All 1,452 mends are among
3,516 inline-level cases; in 4,088 block-level cases the candidate matches
main's 974 correct results with no regressions. The nested-float propagation
boundary below remains unchanged.

**Boundary, not claimed fixed:** the earlier `alone` probe follows a float
inside a preceding nested block. Chromium keeps that float's exclusion active
in the next sibling and places its otherwise-empty inline marker at `x=60`;
this engine does not propagate that nested float band through the non-BFC
parent. Main and the candidate both give `x=0`. The focused comparison isolates
this as a float-context propagation gap, rather than a missing line-marker
coordinate; see the Phase 1041 boundary notes below.

**An inline element used to be laid out and then lost.**

    <p style="margin:0">abcd <span id=d style="position:absolute;left:100px;top:120px">X</span>efgh</p>

`--dump-layout` has `InlineBox #d [x=100 y=120 w=9.63281 h=20]`, which is
where it belongs. `--dump-paint` has no command for it: `abcd` and `efgh` are
drawn and `X` is not. `document.getElementById('d').getBoundingClientRect()`
answers `0 0 0 0`. It is the same for a `b` and an `em`, with one offset,
with both and with none, and with `position: fixed`. A `span` that is the only child of its
block is painted (`<div><span style="position:absolute;left:100px;top:150px">Y</span></div>`
draws `Y` at 100, 150): it is the text beside it that loses it. A badge over
a link's text, an icon over a label and a tooltip in a paragraph are this
shape.

**A block element used to split the line it was in.**

    <div>text <div style="position:absolute;left:100px;top:180px">Z</div> more</div>

`Z` is placed and painted. `text` is drawn at y 28 and `more` at y 48: two
anonymous blocks, one before the box and one after it, where the box is out
of the flow and `text more` is one line.

Phase 1041 takes an originally inline-level box's insertion point through the
ordinary inline run and an anonymous run created around floats or block
children. A block-level out-of-flow box stays outside the inline marker stream
and uses the existing block cursor or containing-block fallback, without
splitting the in-flow line. Its write-up and suite are linked below.

## Files

- `include/litebird/css/StyleResolver.hpp` and `src/css/StyleResolver.cpp`:
  preserve whether an absolute/fixed box was inline-level before blockification,
  including the `inline-flex`/`inline-grid` forms, so empty inline parents still
  use the line-position path.
- `include/litebird/layout/LayoutBox.hpp`: the out-of-flow static-position
  offsets share the field used for inherited float-band offsets by in-flow boxes.
- `src/layout/LayoutBox.cpp`: the inline pass records inline-level markers,
  skips block-level boxes, and the later out-of-flow pass resolves the saved
  point.
- `src/layout/LayoutTree.cpp`: block-child normalization keeps inline-level
  markers in their anonymous run and block-level boxes as siblings for the
  existing block cursor, without splitting the in-flow line.
- `tests/suites/1041-out-of-flow-inline-static-position.cpp`: inline and nested
  inline cases, wrapping, a tall line ended by `<br>`, float intrusion,
  block-level alignment/indent/float controls, `inline-flex`, explicit insets,
  moved ancestors and DOM geometry.
- `tests/layout/1041-inline-static-position.html` and `.js`: the six-question
  Chromium comparison page, including an explicit-inset control.
- `tests/layout/1041-empty-inline-static-position.html` and `.js`: an empty
  inline parent with local, direct-sibling and nested float controls, plus an
  explicit-inset control; it isolates the remaining float-propagation boundary.

Phase 940 already changed the paint walk and block-child normalization to
address the two earlier behaviours; neither was redone here.

## Described in

- `docs/phases/774-an-absolutely-positioned-box-with-no-offsets-takes-its-static-position.md`,
  "What is still open", the last paragraph (the original inline static-position gap).
- `docs/phases/940-an-out-of-flow-inline-box-is-blockified.md`, which records the
  painting and line-splitting fixes already present before this task was resumed.
- `docs/phases/1041-an-out-of-flow-inline-box-takes-its-static-position.md`,
  which records the fix and its boundaries.

## Note

Found by the landing session's trial of #774. Older than #774, which changed
`LayoutBox.cpp` and its header only; Phase 774 named the static position and
wrote no row for it.
