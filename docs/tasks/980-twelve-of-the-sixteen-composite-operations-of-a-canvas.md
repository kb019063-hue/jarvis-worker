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

**Still open:** the twelve, with translucent sources and destinations; and
the ten that were not asked, which whoever takes this asks first.
