# Twelve of the sixteen composite operations of a canvas do not paint what the browser paints: eight paint as `source-over`, three paint something else, and `destination-over` is one off in one channel

Found by the landing session on 8 December 2026 on the page that tried #975
(source-over in premultiplied space; Ternik), and older than it: `main` at
`32f024b` answers as below, and with #975 these sixteen read the same. In
Chromium 158.

On a 4 by 4 canvas: `fillStyle = 'rgba(255, 0, 0, 0.5)'`, `fillRect(0, 0, 4, 4)`;
then `globalCompositeOperation = OP`, `fillStyle = 'rgba(0, 0, 255, 0.5)'`,
`fillRect(0, 0, 4, 4)`; then `getImageData(1, 1, 1, 1).data`. The property
reads back as it was set for all sixteen.

| OP | here | Chromium 158 | |
| :--- | :--- | :--- | :--- |
| `source-over` | `85,0,170,192` | `85,0,170,192` | the same |
| `source-in` | `0,0,255,64` | `0,0,255,64` | the same |
| `destination-out` | `255,0,0,64` | `255,0,0,64` | the same |
| `copy` | `0,0,255,128` | `0,0,255,128` | the same |
| `source-out` | `85,0,170,192` | `0,0,255,64` | paints as `source-over` |
| `source-atop` | `85,0,170,192` | `128,0,128,128` | paints as `source-over` |
| `destination-in` | `85,0,170,192` | `255,0,0,64` | paints as `source-over` |
| `destination-atop` | `85,0,170,192` | `128,0,128,128` | paints as `source-over` |
| `xor` | `85,0,170,192` | `129,0,129,127` | paints as `source-over` |
| `overlay` | `85,0,170,192` | `170,0,85,192` | paints as `source-over` |
| `darken` | `85,0,170,192` | `85,0,85,192` | paints as `source-over` |
| `lighten` | `85,0,170,192` | `170,0,170,192` | paints as `source-over` |
| `lighter` | `255,0,128,255` | `128,0,128,255` | |
| `multiply` | `128,0,0,128` | `85,0,85,192` | |
| `screen` | `255,0,128,128` | `170,0,170,192` | |
| `destination-over` | `170,0,84,192` | `170,0,85,192` | one off in blue |

Only two translucent fills were asked, of one pair of colours. The ten
other blend modes of the standard (`color-dodge`, `color-burn`,
`hard-light`, `soft-light`, `difference`, `exclusion`, `hue`, `saturation`,
`color`, `luminosity`) were not asked.

**Resolved in Phase 1092** ([phase](../phases/1092-compose-in-premultiplied-space.md),
[finding](../findings/1092-composite-operations-were-not-premultiplied.md)):
`set_pixel_safe`'s per-operation ladder is one compositor now, in
premultiplied space the way Skia's raster pipeline composes — integer stages
for Porter-Duff and the simple blends, float stages for the seven without a
lowp stage — and all of the table's cells, the ten unasked blends, and
`source-over`'s one-off channel now print what Chromium 158 prints. The
engine was probed over 27 operations x 3 scenarios (81 cells) against that
browser and differs on none; `tests/suites/1092-twelve-of-the-sixteen-composite-operations.cpp`
holds it to all 81. The probe measured `multiply` on the empty scenario as
`85,0,85,191` where the table above records `192`; the suite pins the
measured `191`.

The PR return's eleven `globalAlpha = 0.5` fill/`drawImage` checks and the
separate source-over magenta `drawImage` regression remain pinned. The suite
also holds a 312-cell Chromium 158 matrix: all 26 operations at `globalAlpha`
0.3 and 0.7, three destination/source pairs, and both `fillRect` and
`drawImage` sources. All 312 cells match on the integrated candidate. This
still does not claim that the separate 15,601-cell exploratory matrix is
entirely identical.

**Still open:** all sixteen, the ten not asked, and the 312 sampled
fractional-alpha cases match Chromium for the tested full-coverage pixels.
The probe is not exhaustive: edge pixels the antialiaser only partly covers
(the engine folds coverage into source alpha before the blend, Skia after it),
other `globalAlpha` values and source paths, and gradients or patterns as the
source of the float seven remain outside these checks.

## Files

`src/render/Canvas2D.cpp`, `tests/suites/1092-twelve-of-the-sixteen-composite-operations.cpp`.

## Described in

[Phase 1092](../phases/1092-compose-in-premultiplied-space.md),
[finding 1092](../findings/1092-composite-operations-were-not-premultiplied.md).

## Note

The independent oracle is Chromium 158 (`@sparticuz/chromium` 158.0.0,
headless), not this engine's own earlier answers: the table's "here" column
was the bug. The suite's 81 composite cells and 312 fractional-alpha cells
are that browser's bytes.
