# Phase 736 — a rectangle is painted from its edges

**Finding:** [`docs/findings/736-a-rectangle-is-painted-from-its-edges.md`](../findings/736-a-rectangle-is-painted-from-its-edges.md)
**Task:** [`docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md`](../tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md),
the two pairs of the `hsl()` family that Phase 722 left open as a painted edge

## What landed

| file | |
| :--- | :--- |
| `src/render/BitmapRenderer.cpp` | `snap_edges` beside `rounded_box_sdf`; the solid fill of a rectangle, its gradient and the border box call it |
| `tests/suites/736-a-rectangle-is-painted-from-its-edges.cpp` | one suite: the two-cells-beside-one-cell geometry, both axes, the gradient over its colour, the border against its background, an integer box that must not move |
| `tests/wpt-reftests/ledger.txt` | the seven fixed pairs deleted (196 lines → 189) |

## What changed

A rectangle used to be painted with its `x`, `y`, `width` and `height` turned
into pixels one by one, each truncated, so its far edge was `int(x) +
int(width)`. Two rectangles that share an edge in layout did not share it on
the bitmap: a table cell at `x = 60.8` of 52.8 ended at 112, where the cell
that spans both columns (`x = 8` of 105.6) ended at 113. Each edge is now
rounded on its own and the painted size is the distance between the two
rounded edges, in the three places that painted a box's edges: the solid fill
of a rectangle without a border radius, the gradient of that rectangle, and
the border box (which rounded its origin and its extent apart, so a border
could end a pixel outside the background it surrounds). Rounded rectangles go
through `rounded_box_sdf` and are untouched.

## How it was verified

`make reftests` (no network, no reference engine), the oracle of this task:

```
$ make reftests
  6/6 controls pass
  502 pairs from 808 pages rendered once each: 313 agree, 189 disagree, 0 could not be graded
  ledger: 189 pair(s) recorded, and exactly those this run
```

`make reftests` printed `306 agree, 196 disagree` before the change. The suite,
`make suite SUITE=tests/suites/736-a-rectangle-is-painted-from-its-edges.cpp`,
passes; its first run, against the renderer as it stood, stopped on the first
assertion. `make test` (757 suites) and `make render-conformance` (`73/75`,
`41/41`, canvas self-test `5/5`, `45016/45016`) are unchanged. The finding has
the seven pairs with their pixel counts, and the whole corpus rendered with
both binaries and compared pixel by pixel.

## What is still open

The finding names three things this phase does not do: a pixel's coverage is
still all or nothing (anti-aliased rectangle edges would be a rasteriser of
their own), `box-shadow` has no spread, `inset` or second shadow — the twelve
`box-shadow` pairs of the ledger are another task — and `README.md` still
describes the `hsl()` family backwards on its reftest row.
