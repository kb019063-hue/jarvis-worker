# Phase 1722: The canvas corpus, restored and extended

## What was missing

[ROADMAP.md](../../ROADMAP.md) row 8 said it in its own words: *"Canvas has
`toDataURL`/`toBlob` and the 2D/WebGL clears but not full visual comparisons"*.
The corpus held one canvas page — a script filling a 40×40 canvas green — so
`clip()`, `translate`/`scale`, gradients, even-odd filling, `clearRect`,
strokes, rotation, `putImageData`, `drawImage`, dashes, path unions, patterns,
`copy`, `globalAlpha`, the blend modes and WebGL's primitives could all have
broken without a recorded pixel changing.

A first attempt at this (Phase 1680, pull request #1680) added three of those
pages. It is not in `main`: `3cd387b45`, the revert of the merge of pull
request #1691, restored the tree of `74a938c` and took every commit landed after
it, that phase among them.

## What changed

`tests/render/reftests.json` gains **six pages and 54 assertions**, every
expected colour computed from the specification:

| page | assertions | what it pins |
| :--- | ---: | :--- |
| `canvas_2d_clip_transform_gradient_hole_copy` | 16 | `clip()`, `translate` + `scale`, a hard-stop `createLinearGradient`, an even-odd path with a hole, `clearRect` |
| `canvas_2d_stroke_rotate_imagedata_dash_pattern` | 15 | 2px `strokeRect` on half-pixel coordinates, a 90° rotation, `putImageData`, `drawImage` of a canvas, `setLineDash`, a non-zero union, `createPattern` |
| `canvas_2d_copy_clears_the_clip` | 6 | `globalCompositeOperation = 'copy'` wipes the clip and keeps only the source |
| `canvas_2d_globalalpha_blends_with_the_backdrop` | 5 | `globalAlpha` 0.5 of black over `#808080` is exactly 64; alpha 0 paints nothing; alpha 1 replaces |
| `canvas_2d_blend_modes_over_a_painted_backdrop` | 7 | `multiply`, `screen`, `difference`, `lighten`, `exclusion`, `overlay` and `source-over` of `#ff0000` over a painted `#808080` backdrop |
| `webgl_draws_a_primitive_and_a_scissored_clear` | 5 | a clip-space triangle painting blue over a red clear, and a scissored clear whose y counts from the bottom |

`make render-conformance`: **101/101 pages match their reference pixels**.

Each point asserted is one the operation covers *wholly* — no edge, no curve,
no fractional coverage — so the expected value is exact rather than a
tolerance. `globalAlpha` 0.5 of white over black is 127.5 and is deliberately
not asserted: that would pin rounding rather than arithmetic.

## What the harness caught

Three expectations written from the standard by hand were wrong, and the run
said so before any of this was committed. They are worth recording because they
are the mistakes this work invites: a hard stop at `0.5` of a 10..18 gradient
falls *between* pixels 13 and 14 rather than on one; `copy` composites over the
whole clip, so earlier fills do not survive it; and `gl.scissor`'s y counts up
from the bottom of the canvas, so `scissor(10, 60, 20, 20)` clears the top
strip. The engine was right in all three cases. A corpus "recorded from the
engine" would have frozen the mistakes instead.

## Verified

```
$ python3 tools/conformance/render_check.py --binary ./build/litebird --no-self-test
Render reftests: 101/101 pages match their reference pixels
```

## Not in this phase

Anti-aliased edges and canvas text are still unmeasured, for want of a tolerance
model: a curve, a diagonal, a fractional edge or a glyph is a blend, and this
corpus asserts exact pixels. WebGL is two pages — a clear and a triangle with a
scissored clear — and not a comparison of GLSL semantics. No engine code
changed: every operation measured here was already right.
