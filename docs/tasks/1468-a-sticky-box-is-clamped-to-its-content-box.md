# A sticky box is clamped to its containing block's content box, not its padding box

**A sticky box is clamped to its containing block's content box, not its padding
box**: a `position: sticky` box never leaves its containing block, and the
containing block is the content box of its parent, so a `padding-top` or
`padding-bottom` on the parent is not travel for the box. This engine clamps to
the padding box, so with `padding-top: 120px` and `bottom: 0` the box moves
60px where Chromium 158 keeps it at 120px.

Still open beneath it: nothing is painted at a sticky shift, and the viewport as a
sticky scrollport.
