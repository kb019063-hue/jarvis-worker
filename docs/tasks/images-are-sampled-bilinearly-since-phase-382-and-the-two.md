# Images are sampled bilinearly since Phase 382, and the two properties that choose it exist

**Images are sampled bilinearly since Phase 382, and the two properties that choose it exist** ([`docs/phases/382-image-smoothing.md`](docs/phases/382-image-smoothing.md), [finding 382](docs/findings/382-no-smoothing-anywhere.md)): `imageSmoothingEnabled` and `imageSmoothingQuality` were **`undefined`** on the context, and every sample this engine took was the nearest pixel — `drawImage` of a 2×2 to 8×8 came out in 8-pixel blocks. Both are **live accessors** registered in `to_js_value`, beside `globalAlpha`/`lineCap`, deliberately not copied onto the object: `fillStyle` and three others *are* copied, and Phases 280 and 370 each had to repair state that copy had shadowed. The enabled flag coerces (`0`/`""` turn it off) and starts `true`; the quality is an **enumeration** — a fourth value is ignored, not stored — and starts `"low"`. Both are carried by `save()`/`restore()` and put back by `reset()`.

**An image at 1:1 must come out exactly, either way** (the half-pixel placement makes the weights `1,0,0,0`), which is what a filter that always blurs fails.

**A pattern is the harder case and it broke Phase 370:** a pattern has no destination rectangle, so the CTM scale must be passed in at the call site — without that, smoothing on by default blended a 1:1 tile edge (`128,128,0` for `0,255,0`) and the four repetition rules stopped holding.

**Phase 626** (finding 626) makes the quality select a filter: `low` is bilinear, `medium` and `high` box-filter a downscale (the area average of the footprint, so a fine checkerboard greys out instead of aliasing), and `high` bicubic-filters an upscale; a 1:1 draw is exact under all three.

**Phase 701** selects the identity path’s quality filters for axis-aligned transformed `drawImage`, including reflections, when the source footprint is at most 64 pixels in each axis.

**Still open:** rotated and sheared `drawImage` footprints and axis-aligned footprints above that bound still filter bilinearly at every quality; the pattern sampler also filters bilinearly, and a sheared pattern's scale is the longer axis of the CTM inverse.

## Files

`src/render/Canvas2D.cpp`, `include/litebird/render/Canvas2D.hpp`, `tests/suites/382-image-smoothing.cpp`, `tests/suites/626-image-smoothing-quality-selects-a-filter.cpp`

## Described in

[`docs/phases/382-image-smoothing.md`](docs/phases/382-image-smoothing.md), [`docs/findings/382-no-smoothing-anywhere.md`](docs/findings/382-no-smoothing-anywhere.md); Phase 626: [`docs/phases/626-image-smoothing-quality-selects-a-filter.md`](docs/phases/626-image-smoothing-quality-selects-a-filter.md), [finding 626](docs/findings/626-the-quality-that-selected-nothing.md); HTML §4.12.5.1

## Note

Assert **both settings**: a filter that ignores the switch passes the scaled draw and fails 1:1, a switch that does nothing passes 1:1 and fails the scaled one. And hand-written pixel expectations in this area have been wrong twice where the engine was right — count the block size before asserting it. Phase 626 adds a suite for the quality selecting a filter (a 9x9 checkerboard to 3x3: `low` aliased to single cells, `medium`/`high` the box mean; 1:1 exact at all three; an upscale differing between `low` and `high`): `make test` 647/647
