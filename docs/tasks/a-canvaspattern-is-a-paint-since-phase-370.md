# A `CanvasPattern` is a paint since Phase 370

**A `CanvasPattern` is a paint since Phase 370** ([`docs/phases/370-a-pattern-is-a-paint.md`](docs/phases/370-a-pattern-is-a-paint.md), [finding 370](docs/findings/370-the-pattern-painted-nothing.md)): before it, `createPattern` returned a correct object, `ctx.fillStyle === pattern` was `true`, and a 16×16 `fillRect` came out `0,0,0` — so the suite asserts **pixels**, not properties. `fillStyle`/`strokeStyle` now take three shapes (colour, `CanvasGradient`, `CanvasPattern`), each clearing the other two; the pattern is a fourth payload on `JsValue`, and it is sampled in **three** rasteriser places (`fillRect`'s fast path, `rasterize_paths`, `stroke_paths`). A pattern's tile is placed in **device space** — the inverse CTM is for gradients, which are user-space; applying it to a pattern moves the tile with the canvas.

**Three defects the pixels found:** `no-repeat` repeated on both axes (the condition was `!= "repeat-y"`, true of `no-repeat`) and nothing could see it until the pattern painted; `restore()` did not restore a style on the object (the same own-property shadowing as Phase 280, and it **predates** this phase — a gradient after `restore()` was wrong too); and a style read back as `"[CanvasPattern]"` instead of the object that was set. The fix removes the own property when the style is not a colour. Sampling is filtered since Phase 382; the tile is still a copy taken at `createPattern` time, where §4.12.5.1 has a canvas-backed pattern see later drawing.

## Files

`src/js/JsValue.cpp`, `include/litebird/js/JsValue.hpp`, `src/render/Canvas2D.cpp`, `include/litebird/render/Canvas2D.hpp`, `src/js/DomHtmlBindings.cpp`, `tests/suites/370-a-pattern-is-a-paint.cpp`

## Described in

[`docs/phases/370-a-pattern-is-a-paint.md`](docs/phases/370-a-pattern-is-a-paint.md), [`docs/findings/370-the-pattern-painted-nothing.md`](docs/findings/370-the-pattern-painted-nothing.md); HTML §4.12.5.1

## Note

A test that reads a pixel must read the pixel it was asked for: `return d[0]` after computing `i` read pixel 0 in every assertion and made a correct engine look wrong. And a tile that separates `repeat` from `repeat-x` has to vary on **both** axes — a striped one cannot
