# The used size of an image is read back for an inline picture, and an auto margin of an image reads back as its length; still open: the auto margins of a flex-item or absolutely positioned picture (a flex item with auto margins is also laid out at `x=0` where the browser centres it), and the auto margins of a block `div` [-]

**Fixed in Phase 1291, finding 1291.** What Phase 1227 left (row 92's open
half) was two defects under one sentence. In the layout, a flex item's auto
margins never took the line's free space (CSS Flexbox §9.5 was missing from
`layout_flex`): a picture with `margin: 0 auto` was laid out at `x=0` where
Chromium 158 centres it at 80, and the row's own case — an 80px picture with
`margin-left: auto` in a row of 200px — sat at `x=0` where the browser has
120. In CSSOM, the resolved value of a margin is the used length, but the
answer of Phase 1227 was gated to a picture in a block container: a flex
item, an absolutely positioned picture (whose §10.3.7 margins the layout
solved into locals only) and any block `div` read the keyword `auto` back,
where the browser reads the split (`80px` for a `div` of 40px in a block of
200px).

`layout_flex` now splits positive free space between the line's auto main
margins on both axes and ignores `justify-content` when it does (§9.5); the
absolute solve writes its margins into the box; and each resolve — the block
child's solve in its parent's placement, the block equation (§10.3.3), the
flex distribution, and `resolve_out_of_flow_positions` — stores what it
solved through `Element::set_used_margins`, from which
`used_auto_margin_of_box` reads the used length for any box. Row 92's
controls hold: an inline-level box's and a float's auto margin still read
`0px`, and the block picture is still centred. The suite
(`tests/suites/1291-a-picture-with-auto-margins-is-centred-wherever-it-is-laid-out.cpp`)
holds the four flex cases (including the row's 120), the column split, the
two absolute cases, the two block-`div` cases and the three controls; the
trial over fourteen readings reads `mended 11, LOST 0` against Chromium 158.

Open from this row still, and not asserted: a column-flex item's vertical
margins read back as the keyword (only the horizontal resolved value is
wired), and a picture whose cross size the line stretches takes its other
size from the ratio before any margin is split — Chromium widens it to the
line (its height follows the ratio) where the engine keeps the picture's
own, a sizing question of its own.
