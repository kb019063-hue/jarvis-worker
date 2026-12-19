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

**Implementation status: Phase 1041 candidate; Lander acceptance pending.**
The inline pass resolves an inline-level marker after the line's alignment,
bidi placement and float intrusion are known. It also handles an inline-level
out-of-flow child that is the only inline child when a local or inherited float
band reaches its empty line. A block-level out-of-flow box in block flow keeps
the existing block cursor. In an IFC it uses a separate zero-width marker: x
stays at the block-start, while y is at the line start or below the line when
in-flow inline content precedes it. Neither `text-align`, `text-indent` nor
float intrusion moves that static x. Explicit insets and the existing
block-flow cursor are preserved.

The IFC path applies max-height and then min-height before returning; min-height
wins if it exceeds max-height. This preserves a positioned wrapper's
`min-height` even when its only inline child is the marker, as well as the
existing empty-inline case. The regression with `min-height:15px` and
`max-height:10px` keeps the wrapper 15px high and puts the following block at
y=25; a second control checks the ordinary block path. Absolute/fixed boxes
also compute `float` to `none`, so a declared float cannot move the positioned
box to the container top or reserve line width.

The candidate also takes the selected overflow-aware remedy for the accordion
regression. After positions settle, `LayoutTree` gathers content, line-box and
inline-fragment bounds bottom-up. `scrollHeight` and `scrollWidth` use those
stored extents when content exceeds the padding box, rather than reporting only
a clamped `height`/`max-height`. A non-visible overflow box keeps its own
scrollable area but clips that overflow from ancestors; only in-flow children
propagate to their parent. The focused suite covers clipped inline text, fixed
and two-line heights, padding/borders, block descendants, horizontal overflow,
clip propagation and opening a panel to its `scrollHeight`.

The full Lander-generated page (7,604 cases, 30,417 output lines), against
Chromium 158 and current `main` `c28f7f49`, reports 2,258 mended and **LOST 0**:
1,452 inline-level and 806 block-level. Inline cases: main matches 712/3,516,
this branch 2,164/3,516. Block-level cases: main matches 974/4,088, this branch
1,780/4,088. The nested-float propagation boundary below remains unchanged.

The two follow-up generators from Lander's comment #7625864937 also ran against
current `main` `c28f7f49` and Chromium 158: the `mh` page (2,731 lines) reports
560 main differences, none with the corrected min/max ordering, 560 mended and
**LOST 0**. Each min-height/max-height conflict measures 15px and leaves the
following block at y=25. `oof2` (15,306 lines) reports 5,936 main differences,
3,861 with the fix, 2,075 mended and **LOST 0**. These are local comparisons;
they do not constitute Lander's acceptance of the corrected head.

The overflow-aware continuation was compared with Chromium 158 and `main`
`96dec67` after both new pages became loss-free. `acc` (2,017 lines) reports
970 main differences, 103 candidate differences, 867 mended and **LOST 0**;
`mh3` (1,025 lines) reports 312, 243, 69 and **LOST 0**, respectively. The
required regressions also hold: `mh` has 560 mended and **LOST 0**; `oof2` has
2,085 mended and **LOST 0**; `oof` has 2,258 mended and **LOST 0**. These are
local comparisons; Lander's acceptance of the updated head is still pending.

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
children. A block-level out-of-flow box stays outside that run and keeps the
line intact; its normal block cursor or IFC-specific hypothetical block point
is recorded separately. Its write-up and suite are linked below.

## Files

- `include/litebird/css/StyleResolver.hpp` and `src/css/StyleResolver.cpp`:
  preserve whether an absolute/fixed box was inline-level before blockification,
  including the `inline-flex`/`inline-grid` forms, so empty inline parents still
  use the line-position path.
- `include/litebird/layout/LayoutBox.hpp`: the out-of-flow static-position
  offsets share the field used for inherited float-band offsets by in-flow boxes.
- `src/layout/LayoutBox.cpp`: the inline pass records inline markers for both
  outside levels; inline-level boxes use the aligned pen, while block-level
  boxes use the unaligned block-start and hypothetical block-flow y.
- `src/layout/LayoutTree.cpp`: block-child normalization keeps inline-level
  markers in their anonymous run and block-level boxes as siblings for the
  existing block cursor, without splitting the in-flow line; a post-layout
  bottom-up walk also computes scrollable overflow from box and line fragments.
- `include/litebird/dom/Element.hpp` and `src/js/DomElementBindings.cpp`:
  retain overflow dimensions only beyond the padding box and expose them to
  `scrollHeight`/`scrollWidth`.
- `tests/suites/1041-out-of-flow-inline-static-position.cpp`: inline and nested
  inline cases, wrapping, a tall line ended by `<br>`, float intrusion,
  block-level alignment/indent/float controls, `inline-flex`, explicit insets,
  moved ancestors and DOM geometry; a min-over-max 15px wrapper and following
  block at y=25, the ordinary block constraint path, empty IFC min-height, and
  a positioned target whose declared float cannot change its static position
  or line width.
- `tests/layout/1041-inline-static-position.html` and `.js`: the six-question
  Chromium comparison page, including an explicit-inset control.
- `tests/layout/1041-block-level-static-position.html` and `.js`: controls for
  block-level static positions in IFCs, preceding inline content and floats,
  inline-flex blockification, and explicit insets.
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
