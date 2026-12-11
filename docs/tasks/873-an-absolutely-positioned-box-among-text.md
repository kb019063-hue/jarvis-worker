# An absolutely positioned box among text: an inline one is never painted, a block one breaks its line

Two defects of one place, the inline formatting context that has an
out-of-flow child. Measured on 7 December 2026 by the landing session, `main`
at `966c74d`.

**An inline element is laid out and then lost.**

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

**A block element splits the line it is in.**

    <div>text <div style="position:absolute;left:100px;top:180px">Z</div> more</div>

`Z` is placed and painted. `text` is drawn at y 28 and `more` at y 48: two
anonymous blocks, one before the box and one after it, where the box is out
of the flow and `text more` is one line.

**Done since (Phase 1060):** the static position of an out-of-flow box inside
a line, which Phase 774 left — the inline pass now records the cursor the box
reached, float intrusion included, and the box is placed there rather than at
the corner of its containing block (`44.08, 0` for the `span` of the first page
with no offsets, where it was `0, 0`). The first two defects above were already
fixed on `main` at `10e357f` when Phase 1060 measured them: an inline box among
text is painted, and an out-of-flow block no longer splits its line.

**Still open:** a float's band does not cross a block boundary here, so the next
block's line avoids the float in Chromium and not in this engine — float
avoidance rather than static position, and a row of its own.

## Files

- `src/layout/LayoutBox.cpp`: the `has_inline_content` pass, which skips an
  out-of-flow child, and the wrapping of inline runs into anonymous blocks,
  which takes an out-of-flow block for a block of the flow.
- `src/render/`: the walk that builds the display list.
- `src/js/DomElementBindings.cpp`: `getBoundingClientRect`.

## Described in

- `docs/phases/774-an-absolutely-positioned-box-with-no-offsets-takes-its-static-position.md`,
- `docs/phases/1060-an-out-of-flow-box-among-text-takes-the-inline-cursor.md`,
- `docs/findings/1060-a-box-among-text-was-placed-at-its-blocks-corner.md`,
  "What is still open", the last paragraph.

## Note

Found by the landing session's trial of #774. Older than #774, which changed
`LayoutBox.cpp` and its header only; Phase 774 named the static position and
wrote no row for it.
