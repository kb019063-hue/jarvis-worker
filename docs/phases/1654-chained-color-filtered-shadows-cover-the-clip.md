# Phase 1654: Chained color-filtered shadows cover the clip

Phase 1629 applies shadow and source as separate clip-wide operations for one
alpha-preserving color filter. Two such filters fell back to the old path:
`brightness(0%) invert(100%)` with `copy`, a green canvas shadow and a blue
rectangle left the destination red outside the source; Chromium clears the
clip and draws the white source.

`replay_captured` now recognizes a nonempty chain consisting entirely of
`brightness`, `contrast`, `grayscale`, `sepia`, `invert`, `hue-rotate` and
`saturate`. Every function preserves the source alpha, so the original captured
silhouette still casts the shadow. The existing independent shadow and source
composition passes can therefore each read the result of the previous pass.
Any chain containing opacity, a spatial filter or an SVG primitive remains on
its previous path; a single opacity filter keeps its existing handling.

## Verification

`WATCH_STATE=/tmp/1654-watch TRY_LOT=build/litebird tools/watch/try.sh tests/canvas/1654-chain-shadow`
compares 1,078 readings with Chromium 158. On the baseline 713 differed; the
change mends 345, loses no matches and leaves 368 differences. It tests two and
three color functions, order-sensitive chains, five destination-reading and two
other operators, overlap, clip and fractional clip, both canvas types,
partially transparent source and global alpha, off-canvas sources, and opacity,
spatial, single-filter and no-filter controls. Remaining differences include
spatial/opacity chains, fractional clip edges and color rounding.

`tools/watch/try.sh tests/canvas/1654-chain-primitives` under the same baseline
and lot compares 90 further readings of fill, stroke, strokeRect, drawImage and
text: 65 mended, zero LOST and 13 left. Text rasterization and clipped image
edges differ independently. The Phase 1629, 1583 and both 1550 browser trials
all lose zero matches. `make suite SUITE=tests/suites/1654-chained-color-filtered-shadow.cpp`
passes 495 exact Chromium readings, including all 345 newly matching answers
and 150 unchanged controls. The 1629, 1583, 1550 and 1380 suites also pass.

## Still open

Chains with opacity, SVG primitives or spatial filters, color and opacity
rounding, partially covered clip edges and snapshot cost remain open. This
change does not claim to address the differences left by the trials.
