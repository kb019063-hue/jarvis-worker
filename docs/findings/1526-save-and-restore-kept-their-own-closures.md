# Finding 1526: save and restore kept their own closures

## Wrong

HTML contexts already exposed `save`/`restore` as prototype methods,
but offscreen contexts each carried their own closures (installed
per context over the renderer's bridge pair, driving the paint
mirrors). On `OffscreenCanvasRenderingContext2D` the pair were own
properties: there was no prototype member to replace, delete or save,
`hasOwnProperty('save')` was true, and a bad receiver threw the
bespoke `OffscreenCanvasRenderingContext2D.save: invalid receiver`
instead of `Illegal invocation`. HTML's prototype pair operated on
the retained stack even after the owner document was discarded,
where Chromium's are inert. Stack contents, mirror values and
rendering already matched Chromium; only the placement, the brand
errors and the discarded-document behaviour were wrong. Phases
1359–1484 left "`save`/`restore` prototype placement" open in so
many words.

## Change

[Phase 1526](../phases/1526-both-contexts-save-restore.md) registers
offscreen `save`/`restore` as prototype methods with HTML's brand
check, and erases the bridge's legacy own pair at association for
both interfaces. The offscreen paint-mirror stack moves verbatim
behind them, keyed off the receiver's exotic — frames captured only
from valid ordinary mirrors, restore writing mirrors directly,
never `[[Set]]` — with one gap closed: a deleted mirror slot now
captures the native value at save, as Chromium's accessors read
native state. HTML `save`/`restore` check the coordinate lifetime
after the brand check and are inert on a discarded document, like
`font`. Native stack behaviour, `reset()`/resize clearing and
rendering are unchanged.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1526.py --main MAIN_BINARY
--candidate build/litebird` reports 99 readings, 21 mended, 0 LOST
and 0 wrong; Phase 1484's `font` page, Phase 1456's `direction`
page, Phase 1424's `globalAlpha` page, Phase 1401's `reset` page,
Phase 1359's `lineDashOffset` page and Phase 1345's `setLineDash`
page are exact or unchanged with 0 LOST, and the 1019 metrics
page's answers are identical to main. The save/restore pixel page
is exact against Chromium (0 browser differences, 0 changed vs
main), and the historic pixel pages are pixel-identical to main
apart from pre-existing differences. The C++ suite
`tests/suites/1526-both-contexts-save-restore.cpp` passes.
