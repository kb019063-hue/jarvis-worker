# The rectangles the browser hands out, and what joins them

**Finding 1387.** The probes of row 16
([task](../tasks/1346-range-rectangles-return-empty-geometry.md)) measured
`Range.getClientRects()`/`getBoundingClientRect()` against Chromium
158.0.8127.0 before any code, and the answers settled five rules the
implementation follows. All of them are pinned by
`tests/suites/1387-range-client-rectangles.cpp`
([probe-1387](../probe-1387/suite.html)) on the engine's side too.

- **One rect per contiguous run of one node on one line.** `Hello world`
  under a whole-node range is one rect, not its words'. The run survives a
  gap in the fragments the selection still covers: `ab  cd`'s second space
  collapses away and no fragment carries it, yet the browser answers one
  rect of the whole line — the run is the node's window on the line, an
  interval, so the walk merges unconditionally on a line the bidi
  rewriter did not reorder (there the pieces' own offset contiguity
  decides). Slices of one node on two lines stay apart.
- **Styled inlines hand out the box of the outermost one the range wholly
  covers — and only that.** The `b` of `<b>ab</b> cd ef`, a range from
  before the `b`, answers three rects: the b's box, its text's, the tail's.
  The `b` of `<b>bo</b>ld`, a range starting inside its text, adds nothing
  (the range reaches *through* the box). With boundaries sitting on a
  b's own edges (`[b,0,b,1]`) the b's box adds nothing. And in
  `<b><i>x</i></b>` wholly covered, only the outer b's box shows — the
  inner one's geometry is already in it. The engine's line fragments carry
  text and replaced boxes only, so the covered inline's box synthesizes
  from the fragments it shows on a line, handed over before its first
  fragment's rect; a decorated inline's empty decoration fragment (padding,
  border) joins that union instead of standing alone — the padding box of
  `<b style="padding-left:10px">xy</b>` wholly covered is the b's own rect.
  A block never hands out a box of its own, partly contained or not.
- **Atomic inlines, empty inlines and brs contribute their own rects.** An
  inline-block answers its border box beside the text after it; a `br`
  answers a zero-width rect at the end of the line it ends, after its
  line's text, and a range whose only content is the br answers that caret
  alone — even with both boundaries sitting on the br's edges, where a
  styled inline's box would have been suppressed.
- **Rect edges are LayoutUnits.** A rect's left edge floors to 1/64 px and
  its right edge ceils: the `cd` of `abcd`, a range from offset 1, is
  19.28 wide (28.91 − 9.63) where the whole node's rect of the same two
  letters is 19.27 — its edges already land on units. A zero-width rect
  keeps its x on the nearest unit rather than spreading across two.
- **The bounding box is the union of the rects**, snapped ones included.

Three measured disagreements stand where they are, and the suite pins none
of them:

- **An empty undecorated span's zero-width rect**: `<span></span>after`
  under a range from before the span answers `0,y 0x19` beside the text's
  rect; the engine gives the span no fragment and no box, so it has nothing
  to synthesize from and answers the text's rect alone. A decorated empty
  inline (the padding fragment) is the browser's.
- **The width of a centered line's rect when the centering offset is not
  LayoutUnit-exact**: the browser floors the line's origin to 1/64 before
  it measures (`centered text here`'s `text` in a 200px line is 38.55 wide
  there, from 99.9921875, and 38.53 on the engine, whose line starts at
  100.0 exactly); the rect's x agrees to the tenth either way, and a
  centering offset that already lands on a unit answers the same on both
  sides.
- **An inline picture's y**: the browser baseline-aligns a 12px picture in
  a 19px line (y 293.2), the engine lays the replaced fragment out at the
  line top (y 290). The picture's own `getBoundingClientRect` disagrees by
  the same 3.2 — that is the inline layout's answer, not the rectangles'.
