# Phase 1722: `globalAlpha`, the blend modes and WebGL drawing

## What was missing

[Phase 1680](../phases/1680-canvas-2d-drawing-in-the-pixel-oracle.md) put canvas
2D's drawing into the pixel corpus and named what it left out: anti-aliased
edges, `globalAlpha` and the blend modes, canvas text, and WebGL beyond a clear
colour. Two of those four are exact arithmetic and can be asserted today.

## What changed

Three more pages, 17 assertions, in `tests/render/reftests.json`:

| page | assertions | what it pins |
| :--- | ---: | :--- |
| `canvas_2d_globalalpha_blends_with_the_backdrop` | 5 | `globalAlpha` 0.5 of black over `#808080` is 64; alpha 0 paints nothing; alpha 1 replaces; half of `#808080` over `#808080` is `#808080` |
| `canvas_2d_blend_modes_over_a_painted_backdrop` | 7 | `multiply`, `screen`, `difference`, `lighten`, `exclusion`, `overlay` and `source-over`, each of `#ff0000` over a painted `#808080` backdrop, against the arithmetic |
| `webgl_draws_a_primitive_and_a_scissored_clear` | 5 | a clip-space triangle painting blue over a red clear, and a scissored clear writing green in the top strip because `gl.scissor` counts y from the bottom |

`make render-conformance`: **101/101 pages match their reference pixels**.

Every colour is computed from the specification — Canvas 2D's global alpha and
the separable blend formulas, and WebGL's primitive assembly and scissor box —
and each point is one the operation covers wholly, so the answer is exact.
`globalAlpha` 0.5 of white over black is 127.5 and is deliberately *not*
asserted: it would pin rounding rather than arithmetic.

## The revert this phase also repairs

Phase 1680's record and its three pages were not in `main` when this phase
started. `3cd387b45` reverted the merge of pull request #1691 and restored the
tree of `74a938c`, which predates Phase 1680 — so the phase's file, its finding,
its task and its three corpus pages all vanished with the tree, and nothing
noticed, because a revert that restores an older tree leaves every check green.
This phase restores all four, and says so in each one's own text.

## Verified

```
$ python3 tools/conformance/render_check.py --binary ./build/litebird --no-self-test
Render reftests: 101/101 pages match their reference pixels
```

The six canvas pages: 16, 15, 6, 5, 7 and 5 assertions, all matching.

## Still open

Anti-aliased edges and canvas text are still out, and for the same reason as
before: this corpus asserts exact pixels, and a curve, a fractional edge or a
glyph is a blend. A tolerance model is its own piece of work. Two of the four
gaps named by Phase 1680 are closed here; two are not.
