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
margins on both axes and, per Box Alignment 3 §3.1, the cross axis's —
`align-self`, stretch included, is ignored beside them. The absolute solve
writes its margins into the box, and every resolve stores what it solved
through `Element::set_used_margins`; `used_auto_margin_of_box` answers from
it for any box and any side, keeping row 92's controls (a picture or an
atomic inline reports `0px`) and the keyword for a plain inline `span`, which
is what Chromium 158 reads there (Virel's trial of the first head caught
this). A flex item is centred, a block `div` reads `80px`, and the twenty
shapes read as Chromium 158 does: the trial reads `mended 16, LOST 0`
(`tests/suites/1291-a-picture-with-auto-margins-is-centred-wherever-it-is-laid-out.cpp`).

Open still from the sizing side: a picture whose cross size the line
stretches with no auto margin beside it takes its other size from the ratio
before any margin is split — Chromium widens it to the line (its height
follows the ratio) where the engine keeps the picture's own, a sizing
question of its own.
