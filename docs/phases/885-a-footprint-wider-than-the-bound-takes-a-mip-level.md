# Phase 885 — a footprint wider than the bound takes a mip level

**Finding:** [`docs/findings/885-the-bound-cut-the-footprint-and-the-rest-rode-the-tent.md`](../findings/885-the-bound-cut-the-footprint-and-the-rest-rode-the-tent.md)

Since Phase 701 the axis-aligned `drawImage` box-filtered a downscale by
averaging the destination pixel's whole footprint, with the walk bounded at
64 pixels an axis — and the bound was a *cut*: a footprint wider than 64 was
clamped to 64 first, so a heavy downscale averaged only the middle of its
footprint and the mean moved with wherever the cut fell. The pattern sampler
(Phase 752) carried the same cut, and the transformed `drawImage` (Phases 701
and 779) had no filter past the bound at all — every quality rode the
bilinear tent, aliased at any reduction. The task row's clause — *footprints
wider than the 64-tile-pixel bound want a mip level, for `drawImage` and
patterns alike* — is what this phase lands.

## What changed

`src/render/Canvas2D.cpp`, with the chain's type in
`include/litebird/render/Canvas2D.hpp`:

- `ImageMip` is one halved level: texel (x, y) is the area average of the 2x2
  block of the level above that overlaps it, an odd edge averaging what it
  has, per channel, no premultiplication — the same no-browser-equivalence
  claim Phase 626 made for the box walk.
- The axis-aligned `drawImage`: a footprint overrunning the bound builds the
  chain down to the first level whose footprint is inside the bound and
  samples its whole window there — the entire footprint averaged, no cut.
  Footprints inside the bound keep the walk over the source bit for bit.
- The transformed `drawImage`: a footprint overrunning the bound, which was
  the bilinear path at every quality, takes the same level chain;
  footprints inside it keep Phase 701's expression bit for bit.
- `CanvasPattern::sample_box`: the `min(fw, 64)` clamp is gone from the
  overrunning case. A footprint wider than the bound builds the chain (lazily,
  once, per pattern) down to 1x1 and samples at the first level whose window
  is at most two pixels, taken unclamped and read through the repetition rule
  on the level's own dimensions — so a repeating axis still takes the
  neighbour tile's pixels at an edge, now the level's. Footprints the bound
  never worried about keep the clamped walk verbatim; nothing below the bound
  moved.

## The suite

`tests/suites/885-a-footprint-wider-than-the-bound-takes-a-mip-level.cpp`
pins the three paths at the bound and past it: a 512-pixel source into 4
pixels (footprint 128) whose probe column averages the whole footprint —
191 where the old cut read only the white half and returned 255 — with the
solid columns exact through the level; the same draw at a footprint of
exactly 64, still the walk, bit for bit; Phase 626's checker pin verbatim;
the transformed draw at footprints 128 and 32; the pattern sampler on the
4x4 level under `repeat` and `no-repeat` (the level's own wrap and clamp), a
striped tile whose corner texel is the stripe's chain of means — 8 where the
old cut, anchored at the tile origin, never saw the stripe at all — the
unchanged walk at a footprint of 32, and the chain's 1x1 floor.

Two pins that recorded the old fallback moved, the way Phase 779 moved
701's rotation pin: `tests/suites/701-axis-transform-image-smoothing.cpp`'s
large-footprint case now asserts `high` at the checker's mean (128) instead
of equal to `low` (255), and
`tests/suites/779-a-rotated-or-sheared-drawimage-samples-at-the-quality-its-footprint-asks-for.cpp`'s
bounded case asserts the quality selecting past the bound — 128 on the mip,
159 on the tent — instead of the qualities agreeing. Both carry a comment
saying what moved and why. Everything inside the bound is bit for bit, and
the canvas toDataURL oracle stays 45016/45016.

## Checks

```
make test    858 suites (855 on main, this suite the new one), cross-origin 114/114
make render-conformance    Canvas toDataURL: 45016/45016 checks agree
make conformance           1973/1973;  js 1154/1158;  dom 678/678;  url 1188/1188;  xml 1718/1718
make diff-trees SEED=20261110    1500/1500;  diff-xml exit 0
make wpt                   9570/9824, the 254 recorded fails unchanged
```

## Still open

A parallelogram-aware sampler would make a shear's box exact instead of
over-measured (the row's other clause). No browser-equivalence claim is made
for filtered values or for the placement beyond the spec's structure.
