# Phase 1676: Opacity and color-filtered shadows cover the clip

Phase 1654 covers chains of alpha-preserving color filters and a shadow. A
chain combining `opacity()` with those filters fell back to the old
covered-pixels-only composition: with `opacity(0%) invert(100%)`, `copy` and
a canvas shadow on a red destination, Chromium clears the clip, but this
engine left red and even drew the unfiltered shadow.

`replay_captured` now recognizes a nonempty chain with at most one opacity
and otherwise exclusively `brightness`, `contrast`, `grayscale`, `sepia`,
`invert`, `hue-rotate` or `saturate`. The color functions preserve captured
alpha, while the opacity scales that alpha for the shadow, including source
pixels outside the canvas. The existing shadow and source passes then
composite separately over the clip. Chains containing multiple opacities,
spatial filters or SVG primitives stay on their previous path.

## Verification

With a baseline in `$WATCH_STATE/pm/litebird` and this build in `TRY_LOT`,
`tools/watch/try.sh tests/canvas/1676-opacity-chain` compares 924 readings
with Chromium 158: 691 differed on baseline, 317 mended, zero LOST and 374
remain. It varies opacity and filter order, compositing operator, overlap,
clipping, both canvas types, off-canvas source, source/global alpha, and
multiple-opacity, spatial, single-filter and no-filter controls. Remaining
differences include opacity/color rounding and fractional clip edges.

`tools/watch/try.sh tests/canvas/1676-opacity-primitives` compares 90 more
readings across fill, stroke, strokeRect, drawImage and text: 30 mended,
zero LOST and 60 remain. The 1654 chain trial mends 74 more with zero LOST;
its primitive trial and the 1629, 1583 and both 1550 trials lose no matches.
`make suite SUITE=tests/suites/1676-opacity-color-chain-shadow.cpp` passes
467 exact Chromium readings, including every newly matching answer in the
main trial and 150 unchanged controls. The 1654, 1629, 1583, 1550 and 1380
suites also pass.

## Still open

Chains with multiple opacities, spatial filters or SVG primitives, color and
opacity rounding, partially covered clip edges and snapshot cost remain open.
The trial's remaining differences are not claimed as fixed.
