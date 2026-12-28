# A canvas pixel that a shape covers in part is not what the browser reads back: 240 of 450, and `fillRect(0.5, 0.5, 4, 4)` leaves its corner pixel clear

Found by the landing session on 9 December 2026 on the page that tried #975
(source-over in premultiplied space, its second head; Ternik), and older
than it: these are the answers of `main` at `a7a3bce`. In Chromium 158.
Each question is one pixel read by `getImageData` from a new 8 by 8
canvas: a shape in one of three colours (`rgb(200, 100, 50)`,
`rgba(17, 34, 51, 0.75)`, `rgba(0, 0, 255, 0.5)`) over nothing, over
`rgba(200, 100, 50, 0.5)` or over opaque white.

| the shape | asked | differ | one of them: the browser, and here |
| :--- | ---: | ---: | :--- |
| `fillRect(o, o, 4, 4)` with `o` 0.5, 0.25, 0.75; the corner, two edges, the inside | 108 | 87 | `rgb(200, 100, 50)` at 0.5, the corner pixel: `199,100,50,128`, and `0,0,0,0` |
| `fillRect(0.5, 0.5, 4, 4)` with `globalAlpha` 0.5 and 0.75 | 36 | 25 | at 0.5, an edge pixel: `199,100,52,64`, and `0,0,0,0` |
| a triangle, `moveTo(0,0) lineTo(8,0) lineTo(0,8)`, filled; six pixels | 54 | 13 | over `rgba(200, 100, 50, 0.5)` at 3,4: `199,100,50,192`, and `201,100,50,192` |
| the same with `globalAlpha` | 18 | 4 | |
| `arc(4, 4, 3, 0, 2 * Math.PI)` filled; six pixels | 54 | 36 | at 1,4: `201,100,51,207`, and `200,100,50,240` |
| a line from 0,4 to 8,4, `lineWidth` 1, 1.5, 2, 3; two pixels | 72 | 18 | 1 wide over white at 3,3: `228,178,152,255`, and `227,177,152,255` |
| `strokeRect(1, 1, 5, 5)`, and at 1.5 | 27 | 16 | at 1,1: `199,100,50,128`, and `200,100,49,191` |
| a clip (a rectangle at 0.5, the triangle, the arc), then `fillRect(0, 0, 8, 8)` | 81 | 41 | the rectangle's corner: `199,100,50,128`, and `199,100,52,64` |
| **all** | **450** | **240** | |

Of the 240, in the channel that is furthest off: 51 are one off, 37 two to
five, 63 six to 32, and 89 more than 32. So two things are in here. The
large ones are coverage itself: which pixels a shape at a fraction
touches, and how much of each (a rectangle at 0.5 covers nothing of its
corner pixel here, and the browser reads that pixel half opaque; the arc's
edge is `240` here and `207` there). The small ones are the rounding of a
covered pixel when it is composited.

`src/render/Canvas2D.cpp` is also what #975 changes: this row is not to be
in work beside it.

## Done in Phase 1260

Closed in [Phase 1260](../phases/1260-canvas-subpixel-coverage-and-aa.md)
([finding 1260](../findings/1260-canvas-edge-coverage-and-shader-blending.md)).
Analytic shader-AA rect/quad/circle coverage, Direct3D/Skia 4× MSAA subpixel
offsets, distinct shader coverage blending (`compose_shader_pixel`), single-rect
continuous clip tracking, partial-coverage `clearRect`, closing `closePath()`
vertices, and `(px + 0.5, py + 0.5)` gradient sampling cut `h.js` mismatches
against Chromium 158 from `748 / 2,197` to `113 / 2,197` (`mended 635, LOST 0`),
`ag.js` from `220 / 1,232` to `44 / 1,232` (`mended 176, LOST 0`), `coverage.js`
from `88 / 128` to `16 / 128` cells (`0 LOST`), `control.js` to `11 / 11`, and
`fillrect.js` to `10 / 10`.

**Still open:** the remaining 113 / 2,197 lines in `docs/probe-975/h.js`
(unpremultiplied hardware 4× MSAA vs A8 mask blending on `H clip triangle`,
`H clip rect ... then triangle`, `H quadratic`, `H triangle*`, and 10
single-LSB rounding points) and the `11/16` vs `9/16` 4-sample offset delta in
`docs/probe-975/coverage.js`.
