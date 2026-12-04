# An absolutely positioned box with no offsets is at the origin, not its static position

CSS 2.1 §10.6.4: when an absolutely positioned box has `top`, `right`,
`bottom` and `left` all `auto`, it stays where it would have been in the flow,
its *static position*. This engine places every such box at the top-left of
its containing block, whatever came before it.

Repro:

    <body style="margin:8px"><p>Some text here</p>
    <div id="c" style="position:absolute;width:50px;height:50px"></div></body>

The paragraph is about 18px tall, so `#c` should be at about y=26. The engine
dumps it at `x=0 y=0`. Its children are shifted by the same amount, so any
page with an absolutely positioned box that follows other content is drawn in
the wrong place.

The corpus page `tests/reference/corpus/abspos-static.html` pins the static
position only for a box that is first in its containing block, which is the
origin, and so it passes. The shape that fails is any other position.

Reftests that need it: `css-backgrounds/background-origin-002`, `-003` and
`-005` (their container is absolute with no offsets, so the image and the red
square it must cover are offset by the same amount). Fixing it should move
those three, and the other `background-origin` pairs will show what remains.

Scope: `src/layout/LayoutBox.cpp` (the absolute positioning of a box whose
offsets are auto), with the static position taken from the flow position the
box would have had. Checked against Chromium through the reference harness
(`make reference-diff`), and by a corpus page that places an absolute box
after text.
