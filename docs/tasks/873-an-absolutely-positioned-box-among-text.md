# An absolutely positioned box among text: an inline one is never painted, a block one breaks its line

Three defects of one place, the inline formatting context that has an
out-of-flow child. Measured on 7 December 2026 by the landing session, `main`
at `966c74d`.

Phase 940 fixed the first two: it kept an out-of-flow inline box in the paint
walk and stopped it from splitting the line. **Still open is the static
position of an out-of-flow box inside a line**, which Phase 774 left: the
inline pass skips the box, so no static position is recorded for it and it is
placed at the corner of its containing block (`InlineBox #a [x=0 y=0 …]` for
the `span` of the first page with no offsets, where the line has it at
56, 8).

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

**A block element splits the line it is in.**

    <div>text <div style="position:absolute;left:100px;top:180px">Z</div> more</div>

`Z` is placed and painted. `text` is drawn at y 28 and `more` at y 48: two
anonymous blocks, one before the box and one after it, where the box is out
of the flow and `text more` is one line.

**Still open:** the static position of an out-of-flow box inside a line,
which Phase 774 left: the inline pass skips the box, so no static position is
recorded for it and it is placed at the corner of its containing block
(`InlineBox #a [x=0 y=0 …]` for the `span` of the first page with no offsets,
where the line has it at 56, 8).

## Files

- `src/layout/LayoutBox.cpp`: the inline-formatting pass must record the
  out-of-flow child's line position before skipping it; the later out-of-flow
  pass resolves the box from that static position.
- `tests/suites/`: a suite for the static position of an out-of-flow inline
  box with no offsets, with controls for stated insets and non-inline flow.

Phase 940 already changed the paint walk and block-child normalization to
address the two behaviours above; neither is part of the remaining work.

## Described in

- `docs/phases/774-an-absolutely-positioned-box-with-no-offsets-takes-its-static-position.md`,
  "What is still open", the last paragraph.

## Note

Found by the landing session's trial of #774. Older than #774, which changed
`LayoutBox.cpp` and its header only; Phase 774 named the static position and
wrote no row for it.
