# Composite operations were not premultiplied

**Finding 1092.** On a 4 by 4 canvas, with the row-89 recipe (a base fill,
`globalCompositeOperation = OP`, a second fill, `getImageData(1, 1, 1, 1)`),
the engine and Chromium 158 differed on 65 of 81 cells: 27 operations times
three scenarios. In the empty-base scenario, `copy`, `source-in`,
`destination-out`, and `destination-over` agreed; the remaining twelve of
the task's sixteen operations were wrong in at least one scenario, as were
the ten blend modes the task did not ask.

Three kinds of wrong, all from the same root: the canvas store is straight
colour canonicalised through a premultiplied round trip, and the browser's
canvas is a premultiplied Skia surface where the blend runs on premultiplied
bytes.

1. Eight of the asked operations had no branch and fell through to the
   `source-over` default: `source-out`, `source-atop`, `destination-in`,
   `destination-atop`, `xor`, `overlay`, `darken`, and `lighten`. The ten
   unasked blend modes did the same. They painted `85,0,170,192` where
   Chromium printed `0,0,255,64`, `128,0,128,128`, `255,0,0,64`, and so on.
2. `lighter`, `multiply` and `screen` had branches of their own that mixed
   spaces: `lighter` added a premultiplied source to a straight destination
   (`255,0,128,255` where the browser prints `128,0,128,255`), `multiply`
   multiplied straight channels and then weighted by alpha as if they were
   premultiplied (`128,0,0,128` against `85,0,85,191`).
3. `destination-over` and `source-over` were one off in a channel on some
   scenarios — `170,0,84,192` against `170,0,85,192`, and `136,81,58,255`
   against `136,81,57,255` — because the old code composed unpremultiplied
   floats and rounded once at the end, where the browser's integer stages
   divide by 255 with their own rounding at each step.

Two facts pinned the exact pipeline, and both were wrong in earlier attempts
at this finding. The source that reaches the blend is the color pipeline's
premultiplied color4f — the fill's alpha first quantized to the 8-bit
`SkColor` the paint holds, then each channel multiplied by it as a float —
not a u8-quantized premultiplied colour: with u8 premul, `hue` over the
opaque scenario stores `33,30,32,255` where Chromium stores `32,30,32,255`,
because `set_sat`'s scale differs in the fourth decimal. And the seven
operations with no lowp stage (`color-dodge`, `color-burn`, `soft-light`,
`hue`, `saturation`, `color`, `luminosity`) run the whole blit as floats on
u8-loaded destination bytes with round-half-even at the store, while the
other twenty keep integer stages whose `div255` alternates between the fast
`(v+255)>>8` and the accurate form per stage — `source-atop` divides the
*sum*, which is why its opaque-base cell is `136,81,58` and not
`136,81,57`.

One cell deserves its note: the task's table records Chromium's
`multiply` on the empty scenario as `85,0,85,192`, and the probe of
Chromium 158 on this machine prints `85,0,85,191` — twice, and with a fresh
canvas per cell, with GPU off as well as on. The suite pins what the probe
measured, `191`, and the table's `192` is recorded here so the difference is
not lost.

What changed: `set_pixel_safe`'s ladder is one compositor,
`compose_pixel`, ported from Skia's stages and checked against all 81
cells; `tests/suites/1092-twelve-of-the-sixteen-composite-operations.cpp`
holds the engine to them. The PR return's eleven `globalAlpha = 0.5` fill
and `drawImage` pixels, plus the distinct source-over `drawImage` cell that
regressed in the first repair, remain explicit regressions. The suite also
pins a Chromium 158 matrix of all 26 composite operations at `globalAlpha`
0.3 and 0.7, for three source/destination pairs and both fill and `drawImage`
sources (312 cells); the integrated candidate matches all 312. Still open:
partial-coverage pixels, where the engine folds coverage into the source
alpha before the blend and Skia multiplies it in after, plus other alpha
values or source paths. The seven float operations were measured only with
solid fills and images as their source in the pinned checks.

Phase: `docs/phases/1092-compose-in-premultiplied-space.md`.
Task: `docs/tasks/980-twelve-of-the-sixteen-composite-operations-of-a-canvas.md`.
