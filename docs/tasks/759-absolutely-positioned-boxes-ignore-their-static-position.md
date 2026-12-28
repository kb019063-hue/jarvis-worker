# An absolutely positioned box with no offsets is at the origin, not its static position

CSS 2.1 §10.6.4: when an absolutely positioned box has `top`, `right`,
`bottom` and `left` all `auto`, it stays where it would have been in the flow,
its *static position*. This engine places every such box at the top-left of
its containing block, whatever came before it.

**Done in Phase 774** ([phase](../phases/774-an-absolutely-positioned-box-with-no-offsets-takes-its-static-position.md),
[finding](../findings/774-an-absolutely-positioned-box-was-placed-at-the-corner-of-its-containing-block.md)).
`layout_block` now records the flow cursor where it skips an out-of-flow child,
and `resolve_out_of_flow_positions` reads it back on both axes for a box that
states no offset, measured against Chromium 158 rather than guessed at: the
record is relative to the parent's content origin because a box inside an
absolutely positioned box is placed before that box's own children are, the
horizontal answer is the parent's *content* edge and not the containing block's
padding-box edge, and the static position is the top of the **margin** box, so
out-of-flow margins add instead of collapsing. `abspos-static.html` grows from 4
graded boxes to 19 and every one agrees exactly; `make reference-diff` is 30
pages, 180 boxes, 0 disagree; `make test` is 787 suites passing; and five
`css-backgrounds/background-origin` reftest pairs moved from disagreeing to
agreeing with none that agreed before moving. Three things beside this row are
left named in the phase doc and not fixed here: the user-agent sheet's
`p { margin: 8px 0 }` where the standard says `1em` — which is why the repro
below is still 15px out, a plain `<div style="margin-top:16px">` in its place
being exact — an absolutely positioned box with `width:auto` that does not
shrink to fit, and an out-of-flow box inside an inline formatting context.

**The first of those three is done** ([Phase 1070](../phases/1070-a-paragraphs-top-margin-is-its-own-em.md),
[finding 1070](../findings/1070-the-ua-sheet-gave-a-paragraph-half-its-margin.md)):
`p` is `margin: 1em 0` now, resolved against the paragraph's own font size. The
"15px out" above was 8px when it was measured, because the page has moved since
this row was written. The two that remain are `width:auto` shrink-to-fit, which
Phase 887 already mended ([873](873-an-absolutely-positioned-box-with-width-auto-does-not-shrink-to-fit.md)),
and the out-of-flow box in an inline formatting context (row 3, #1041).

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
