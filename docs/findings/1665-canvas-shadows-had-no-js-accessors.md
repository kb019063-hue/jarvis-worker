# Finding 1665: canvas shadows had native state but no JS accessors, and the own accessors pages reached filtered and serialised wrongly

## Wrong

Neither `CanvasRenderingContext2D.prototype` nor
`OffscreenCanvasRenderingContext2D.prototype` carried
`shadowColor`, `shadowBlur`, `shadowOffsetX` or
`shadowOffsetY`. The state was native and painted correctly,
but JavaScript reached it only through captured-owner own
accessors installed by the legacy renderer bridge
(`src/render/Canvas2D.cpp` on DOM contexts), whose semantics
differed from Chromium 158 throughout: the colour serialised
as `rgba(0,0,0,0.000000)` (no spaces, six-place alpha) instead
of Chromium's `rgba(0, 0, 0, 0)` / `#rrggbb`; an unparseable
colour (number, `null`, boolean, plain object) reset the
colour to black instead of retaining the previous one;
`shadowBlur` stored negatives, `NaN` and infinities;
`shadowOffsetX/Y` stored `NaN` and infinities (`1e308` read
back `Infinity`); and no value narrowed through float
(`0.1` read back `0.1`, not Chromium's `0.10000000149011612`).
Prototype wrappers, descriptor probes and cross-realm saved
accessors found nothing to hold on to.

## Change

[Phase 1665](../phases/1665-both-contexts-shadow-members.md)
installs the four members as shared, brand-checked prototype
accessors on both interfaces in `setup_canvas_2d_context`:
`shadowColor` converts as a DOMString and parses as a CSS
colour, retaining the previous colour silently when
unparseable, and serialises as `#rrggbb` or
`rgba(r, g, b, a)` with Chromium's spacing and shortest
round-trip alpha; the three lengths convert as unrestricted
doubles, retain on non-finite results (blur also on
negatives), and narrow through float with saturation at
`±FLT_MAX`. `associate_canvas_2d` erases the legacy own
accessors on DOM contexts (the standalone renderer bridge
keeps them), and a discarded document's shadow fields reset
at discard with no lifetime rejection, mirroring image
smoothing. Native storage, save/restore, `reset`, resize and
painting are unchanged.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1665.py
--main MAIN_BINARY --candidate build/litebird` reports 114
readings, 73 mended, 0 LOST and 0 wrong; the predecessor canvas
pages (including Phase 1484's 368-reading font page) are exact
or unchanged with 0 LOST, and the 1019 metrics page's answers
are identical to main. The shadow pixel page (unblurred offset
shadows) is exact against Chromium, and the historic pixel
pages are pixel-identical to main apart from pre-existing
differences. The C++ suite
`tests/suites/1665-both-contexts-shadow-members.cpp` passes.
