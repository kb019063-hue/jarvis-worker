# Finding 1291: the auto margins of a flex item and an absolutely positioned box are never split, and a used auto margin reads back as the keyword

A flex item's auto margins never absorbed the line's free space — the
algorithm's CSS Flexbox §9.5 step was missing, so a picture with
`margin: 0 auto` sat at `x=0` where Chromium 158 centres it (and
`margin-left: auto` alone sat at `x=0` where the browser has 120). An
absolutely positioned box's margins were solved (CSS 2.1 §10.3.7) but only
into locals, and a block `div`'s were solved and placed — yet CSSOM read the
keyword `auto` back for all three, the used-length answer of row 92 being
gated to a picture in a block container.

The flex distribution now splits positive free space between the line's auto
main margins (both axes), the absolute solve writes its margins into the
box, and every resolve stores what it solved through
`Element::set_used_margins`; `used_auto_margin_of_box` answers from it for
any box, keeping row 92's controls (an inline-level box or a float reports
`0px`). A flex item is centred, a block `div` reads `80px`, and the twelve
shapes read as Chromium 158 does: the trial reads `mended 11, LOST 0`
(`tests/suites/1291-a-picture-with-auto-margins-is-centred-wherever-it-is-laid-out.cpp`).
Open still: the vertical read-back, and the cross-stretch sizing that gives
a stretched picture its ratio height before any margin is split.
