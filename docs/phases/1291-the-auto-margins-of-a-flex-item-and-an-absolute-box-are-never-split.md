# Phase 1291: the auto margins of a flex item and an absolute box are never split, and a used one reads back as the keyword

Row 825's open half (the row Phase 1227 left): "the auto margins of a
flex-item or absolutely positioned picture (a flex item with auto margins is
also laid out at `x=0` where the browser centres it), and the auto margins of
a block `div`". Two defects sat under it. In the layout, a flex item's auto
margins were never given the line's free space — `layout_flex` counted them
as zero in the hypothetical margin box (correctly) and then never resolved
them, so the item stayed at the line's start where Chromium 158 centres it
(the row's `x=0` against the browser's 120, on a picture of 80px with
`margin-left: auto` in a row of 200px). In CSSOM, the resolved value of a
margin is the used length, but `used_auto_margin_of_image` (row 92) answered
only for a picture in a block container: a flex item, an absolutely
positioned box and any block `div` kept the computed keyword `auto`, where
the browser reads back the split.

The flex algorithm's rule is CSS Flexbox §9.5: positive free space on a line
goes to the items' auto main margins, in equal shares, and `justify-content`
is then ignored. `layout_flex` now does this on both axes — the row loop
gives the share to `margin-left`/`margin-right`, the column loop to
`margin-top`/`margin-bottom` — and a margin that gets no free space (zero or
negative) resolves to 0, as the section says. The margins are written into
the item's `dimensions.margin`, so placement (`x_cursor` + the margin) moves
the box exactly as the browser has it: `margin: 0 auto` centres (x=80 in a
200px row), `margin-left: auto` alone takes the whole space (x=160, or x=120
for the row's 80px picture), and a second item after a 50px sibling reads
110px, the free space left of it. The column case (a `flex: none` picture
with `margin-top: auto` in a 100px column) sits at y=40, the same split.

The read-back's answer is now the layout's own. Each place that resolves an
auto margin stores what it solved through a new `Element::set_used_margins`
(mirroring `used_insets`): the block child's solve in the parent's placement
(the code that already centred a block picture in Phase 1227), the block
equation of CSS 2.1 §10.3.3 in `layout_block`, the flex distribution above,
and `resolve_out_of_flow_positions`, which solves §10.3.7's margins for an
absolutely positioned box but kept them in locals — it now writes them into
`dimensions.margin` too, so `measured_left` reads back the same numbers the
placement used. `used_auto_margin_of_image` becomes
`used_auto_margin_of_box`: any element, not just a picture; the layout's
stored used margin answers, and the controls of row 92 stay as they were —
an inline-level box or a float reports `0px` (CSS 2.1 §10.3.2 and §10.3.5).
A block `div` with `margin: 0 auto` reads `80px` now, and the twelve shapes
of the trial read as one browser.

`tests/suites/1291-a-picture-with-auto-margins-is-centred-wherever-it-is-laid-out.cpp`
holds the row's shapes and the row 92 controls: the four flex cases (both,
left alone, right alone, the row's 80px picture, a second item), the column
split's y, an absolutely positioned picture with both margins and with the
left alone, a block `div` with both and with the left alone, and the inline,
floated and block pictures of Phase 1227. The trial
(`tools/watch/try.sh /tmp/trial/p1291`, main at `b449249`) reads
`mended 11, LOST 0` — main differed from the browser on 11 of the 14 lines,
the binary with this phase on none.

Two things the phase did not take: the vertical margins of a column-flex
item still read back as the keyword (only the horizontal resolved value is
wired through `computed_value`), and a picture whose cross size the line
stretches takes its other size from the ratio before any margin is split —
`align-items: stretch` on an auto cross size widens the picture, its height
follows the ratio, and the free space the margins then split is the
browser's (that sizing is a question of its own). Grid items' auto margins
keep the keyword as before.

One corpus case asked after the point jsdom answers differently:
`style.dat`'s "a length comes back in px" read a block `div`'s
`margin-left: auto` back, and jsdom — the corpus's recorded reference —
answers the computed keyword where the standard and Chromium 158 answer the
used length. The case now asks what jsdom and the standard agree on (the
row's rule of `tests/dom-conformance/README.md`, "Where jsdom is not the
standard"; its table gains the row), and the used length is asserted in the
1291 suite instead. `run_dom_conformance.py --reference` agrees with the
recorded expectation, and the floor reads 678/678.
