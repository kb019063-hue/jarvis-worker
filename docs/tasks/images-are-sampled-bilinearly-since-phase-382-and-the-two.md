# Images are sampled bilinearly since Phase 382, and the two properties that choose it exist

**Images are sampled bilinearly since Phase 382, and the two properties that choose it exist** ([`docs/phases/382-image-smoothing.md`](docs/phases/382-image-smoothing.md), [finding 382](docs/findings/382-no-smoothing-anywhere.md)): `imageSmoothingEnabled` and `imageSmoothingQuality` were **`undefined`** on the context, and every sample this engine took was the nearest pixel — `drawImage` of a 2×2 to 8×8 came out in 8-pixel blocks. Both are **live accessors** registered in `to_js_value`, beside `globalAlpha`/`lineCap`, deliberately not copied onto the object: `fillStyle` and three others *are* copied, and Phases 280 and 370 each had to repair state that copy had shadowed. The enabled flag coerces (`0`/`""` turn it off) and starts `true`; the quality is an **enumeration** — a fourth value is ignored, not stored — and starts `"low"`. Both are carried by `save()`/`restore()` and put back by `reset()`.

**An image at 1:1 must come out exactly, either way** (the half-pixel placement makes the weights `1,0,0,0`), which is what a filter that always blurs fails.

**A pattern is the harder case and it broke Phase 370:** a pattern has no destination rectangle, so the CTM scale must be passed in at the call site — without that, smoothing on by default blended a 1:1 tile edge (`128,128,0` for `0,255,0`) and the four repetition rules stopped holding.

**Phase 626** (finding 626) makes the quality select a filter: `low` is bilinear, `medium` and `high` box-filter a downscale (the area average of the footprint, so a fine checkerboard greys out instead of aliasing), and `high` bicubic-filters an upscale; a 1:1 draw is exact under all three.

**Phase 701** (Dunlin) makes the axis-aligned transformed `drawImage` select the same filters from the inverse footprint, reflections included, with the area walk bounded at 64 pixels an axis; rotation, shear and larger footprints remain open there.

**Phase 752** ([phase](../phases/752-the-quality-a-pattern-samples-at.md), [finding](../findings/752-the-pattern-was-filtered-by-a-transform-that-never-touched-it.md)) takes the pattern-sampler piece: the filter decision now reads the footprint of one device pixel in tile space off the inverse of the pattern's own `setTransform` — per axis, as the inverse's column lengths, exact for scale and rotation — instead of the CTM's inverse, which the tile is never placed by and which it read inverted (so every non-identity CTM filtered 1:1 tiles, and the clamp-at-the-edge stencil streaked the edge column across the fill — the streak Phase 382's part 5 asserted as "interpolation", now asserted as exactness). The quality selects the filter as `drawImage`'s does: `medium`/`high` box-filter a downscale (bounded at 64 tile pixels an axis), `high` bicubic-filters an upscale, stencils read through the repetition rule, and the fast paths sample pixel centres. `tests/suites/752-the-quality-a-pattern-samples-at.cpp` holds the values, cross-checked against an independent walk of the same filter; the Canvas toDataURL oracle stays 45016/45016.

**Phase 764** ([phase](../phases/764-a-patterns-tile-follows-the-ctm.md)) places the tile by the CTM composed with the pattern's own `setTransform` — a scaled fill magnifies the tile as the browsers do instead of drawing more, smaller ones — with the filter's footprint read off the composite inverse, so the quality selection runs on the placement too; `tests/suites/764-a-patterns-tile-follows-the-ctm.cpp` holds the magnified, phase-shifted, shrunk, composite-1:1 and quarter-turned cases, and Phase 382's part 5 again asserts that the settings differ on a magnified fill, now for the right reason.

**Phase 779** ([phase](../phases/779-a-rotated-or-sheared-drawimage-samples-at-the-quality-its-footprint-asks-for.md), [finding](../findings/779-the-remainder-was-asserted-and-the-formula-was-pinned.md)) takes `drawImage`'s rotation/shear remainder: the filter decision reads the footprint off the composite inverse's column lengths — the same measure the pattern sampler takes, exact for a quarter turn, an over-measure for a shear — so `medium`/`high` box a rotated or sheared downscale and `high` bicubics an upscale instead of every quality riding the bilinear tent (which 701's own suite had asserted as `low` equal to `high`); `tests/suites/779-a-rotated-or-sheared-drawimage-samples-at-the-quality-its-footprint-asks-for.cpp` pins the turned, sheared, 1:1-turned and bounded cases, cross-checked against an independent walk of the same filters, and the axis-aligned expression keeps Phase 701's rounding bit for bit — reassociating it moved box edges by an ulp and shifted its recorded answers.

**Still open:** footprints wider than the 64-tile-pixel bound want a mip level, for `drawImage` and patterns alike; a parallelogram-aware sampler would make a shear's box exact instead of over-measured. No browser-equivalence claim is made for filtered values or for the placement beyond the spec's structure.

## Files

`src/render/Canvas2D.cpp`, `include/litebird/render/Canvas2D.hpp`, `tests/suites/382-image-smoothing.cpp`, `tests/suites/626-image-smoothing-quality-selects-a-filter.cpp`

## Described in

[`docs/phases/382-image-smoothing.md`](docs/phases/382-image-smoothing.md), [`docs/findings/382-no-smoothing-anywhere.md`](docs/findings/382-no-smoothing-anywhere.md); Phase 626: [`docs/phases/626-image-smoothing-quality-selects-a-filter.md`](docs/phases/626-image-smoothing-quality-selects-a-filter.md), [finding 626](docs/findings/626-the-quality-that-selected-nothing.md); HTML §4.12.5.1

## Note

Assert **both settings**: a filter that ignores the switch passes the scaled draw and fails 1:1, a switch that does nothing passes 1:1 and fails the scaled one. And hand-written pixel expectations in this area have been wrong twice where the engine was right — count the block size before asserting it. Phase 626 adds a suite for the quality selecting a filter (a 9x9 checkerboard to 3x3: `low` aliased to single cells, `medium`/`high` the box mean; 1:1 exact at all three; an upscale differing between `low` and `high`): `make test` 647/647
