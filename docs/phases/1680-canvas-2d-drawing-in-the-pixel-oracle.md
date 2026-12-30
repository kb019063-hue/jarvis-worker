# Phase 1680: Canvas 2D drawing in the pixel oracle

## What was missing

`ROADMAP.md` row 8 stated it plainly: *"Canvas has `toDataURL`/`toBlob` and the
2D/WebGL clears but not full visual comparisons"*. `tests/render/reftests.json`
held one canvas page — a script filling a 40×40 canvas green — so `clip()`,
`translate`/`scale`, gradients, even-odd filling, `clearRect`, strokes,
rotation, `putImageData`, `drawImage`, `setLineDash`, path unions, patterns and
compositing could all have broken without a recorded pixel changing.

## What changed

`tests/render/reftests.json` gains three pages and 37 assertions:

| page | assertions | what it pins |
| :--- | ---: | :--- |
| `canvas_2d_clip_transform_gradient_hole_copy` | 16 | `clip()`, `translate` + `scale`, a hard-stop `createLinearGradient`, an even-odd path with a hole, `clearRect` |
| `canvas_2d_stroke_rotate_imagedata_dash_pattern` | 15 | 2px `strokeRect` on half-pixel coordinates, a 90° rotation, `putImageData`, `drawImage` of a canvas, `setLineDash`, a non-zero union, `createPattern` |
| `canvas_2d_copy_clears_the_clip` | 6 | `globalCompositeOperation = 'copy'` wipes the clip and keeps only the source |

`ROADMAP.md` row 8's clause now says which of that gap is closed and which is
not, and the task file `docs/tasks/1680-canvas-2d-has-its-own-pixels-in-the-oracle.md`
carries what is left (anti-aliased edges, `globalAlpha` and the blend modes,
canvas text, WebGL beyond a clear).

## How the expectations were produced

By reading the specifications, not the engine: the painting model in HTML's
`canvas` section and Canvas 2D's state and compositing model. Every pixel
chosen is one the operation covers *wholly* — no edge, no curve, no fractional
coverage — so the expected value is exact rather than a tolerance.

Two of the first attempts were wrong, and the harness said so; both are worth
recording because they are the mistakes a person makes writing this by hand:

- **A hard stop is not a position, it is two stops.** `createLinearGradient(10,
  0, 18, 0)` with a stop at `0.5` gives 10..13 one colour and 14..17 the next,
  because the 0.5 point falls between pixel 13 and pixel 14.
- **`copy` composites over the whole clip, not the source's rectangle.** In the
  first draft the `copy` case sat at the end of a page whose earlier fills were
  asserted to survive. They do not: `copy` clears everything the clip held and
  replaces it with the source, which is what the engine does and what the
  third page now asserts.

## Verified

```
$ python3 tools/conformance/render_check.py --binary ./build/litebird --no-self-test
Render reftests: 98/98 pages match their reference pixels
```

The three new pages: 16/16, 15/15 and 6/6 assertions. `render_check.py` decodes
the PNG with its own decoder, so a fault in the engine's writer cannot be
reproduced faithfully by the checker.

## Not in this phase

No engine code changed: the operations measured here were already right. That
is the honest result — the corpus was the gap, not the engine — and the phase
adds the pixels that would notice if any of them broke.
