# Phase 1303 — Gradient backgrounds use their tile geometry

**Finding:** [`docs/findings/1303-the-gradient-path-left-background-tile-properties-unread.md`](../findings/1303-the-gradient-path-left-background-tile-properties-unread.md)
**Task:** [`docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md`](../tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md), the gradient half of background size and repeat reftests.

## What changed

`PaintCommand.cpp` now sends gradient layers with non-default `background-size`,
`background-position` or `background-repeat` through `background_tile_geometry`,
the same size/position/repeat calculation used for URL layers. A repeated tile
walk starts at the tile at or before the clipping edge, preserving the phase of
a positioned gradient while covering the whole clip.

The compatibility boundaries are deliberate. A default `auto`/`repeat` gradient
still paints its clip as one rectangle. A clip exactly covering the viewport
also remains one rectangle: the root-background references model a propagated
canvas with a full-viewport positioned gradient, and tiling that reference
changed its expected picture. The shared canvas command itself is unchanged.

A pixel suite checks explicit-size repeated gradients, `space` gaps, `round`
stretching and four-value far-edge positioning. The vendored reftest ledger now
records six healed pairs:

- `background-repeat-space-1a`
- `background-repeat-space-1c`
- `background-repeat-space-4`
- `background-repeat-space-5`
- `background-repeat-space-6`
- `background-repeat-space-7`

`make reftests` grades 502 pairs: 373 agree and 129 disagree. The existing
viewport/root-background pairs stay as they were; the ledger was rewritten from
this run, rather than edited by hand.

## Verified

```
$ make suite SUITE=tests/suites/1303-gradient-backgrounds-use-tile-geometry.cpp
  one_suite: 1 suite(s) passed, each alone: gradient_backgrounds_use_tile_geometry

$ make reftests-write
  502 pairs from 808 pages rendered once each: 373 agree, 129 disagree, 0 could not be graded
  ledger.txt rewritten: 129 pair(s) this engine paints apart
```

The allowed sanitizer-suite attempt timed out after 20 minutes while the
compiler was killed building `src/js/DomStyleBindings.cpp`; it produced no
sanitizer test result and was not retried.

## Still open

The reftest pairs `background-repeat-space-1b`, `background-repeat-space-2` and
`background-repeat-space-3` still differ, as do other background-size and
repeat pairs in the task. The task remains open; this phase records only the six
pairs above.
