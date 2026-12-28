# Finding 736 — a rectangle was painted from four truncated numbers, not from its edges

**Phase:** [`docs/phases/736-a-rectangle-is-painted-from-its-edges.md`](../phases/736-a-rectangle-is-painted-from-its-edges.md)
**Task:** [`docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md`](../tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md),
the two pairs that Phase 722 left open as "a painted edge, not a colour"
**Found by:** `make reftests`, the corpus of Phase 714; `docs/findings/722-hsl-converts-an-out-of-range-component.md`
names the pixel column and the line

## What was wrong

`BitmapRenderer::execute_command` painted a plain rectangle by turning each of
its four numbers into a device pixel on its own:

```cpp
fill_rect(static_cast<int>(tr.x), static_cast<int>(tr.y),
          static_cast<int>(tr.width), static_cast<int>(tr.height), arg.color);
```

`static_cast<int>` truncates toward zero, so the rectangle's far edge was
`int(x) + int(width)`. That is not `int(x + width)` whenever the fractions add
up, and it is never the far edge of the rectangle painted next to it. A
rectangle is a pair of edges, and a rasteriser that paints boxes by rounding
each edge is the rule every other engine follows: the box covers the pixels
whose centres lie inside it, which is `round(x)` up to `round(x + width)`.

The same command had the same fault twice more:

- the gradient of a rectangle (`has_grad`) ran from `int(tr.x)` to
  `int(tr.x + tr.width)` — one of the two edges truncated, the other already
  an edge — so it could stop one pixel short of the colour under it;
- the border box rounded its origin and its extent apart
  (`round(tr.x)`, `round(tr.width)`), so a border's right band could land one
  pixel outside the background it surrounds, which is painted by the command
  above.

Seven pairs of the corpus were this and nothing else. In each the test page
lays a table out in `em`, so cells land on fractional pixels and the
reference page spans two columns with one cell:

| pair | pixels that differed | where | what the old painter did |
| :--- | ---: | :--- | :--- |
| `css-color/hsl-clamp-negative-saturation.html` | 38 | `x = 112`, 38 rows | second cell `[60.8, 113.6)` painted `[60, 112)` |
| `css-color/hsla-clamp-negative-saturation.html` | 38 | `x = 112`, 38 rows | the same |
| `css-color/t41-html4-keywords-a.xht` | 320 | `x = 112`, 320 rows | the same |
| `css-color/t421-rgb-clip-outside-gamut-b.xht` | 152 | `x = 112`, 152 rows | the same |
| `css-color/t422-rgba-clip-outside-device-gamut-b.xht` | 152 | `x = 112`, 152 rows | the same |
| `css-color/t43-svg-keywords-a.xht` | 504 | `x = 112`, 504 rows | the same |
| `css-color/t422-rgba-values-meaning-b.xht` | 95 | `y = 397`, `x = 46…140` | the last row of the cells, `int(379.2) + int(19.2) = 398`, fell outside the table's own background, `int(321.6) + int(76.8) = 397`; a cell with alpha 0.8 then showed the white page through it, `(51, 255, 51)` instead of `(0, 204, 0)` |

The first six are the two-cells-beside-one-cell geometry: the test's cells are
at `x = 8` and `x = 60.8`, 52.8 wide, and the reference's `colspan=2` cell is
at `x = 8`, 105.6 wide. The two cells painted `[8, 60)` and `[60, 112)` and
the one cell `[8, 113)`; the column `x = 112` is the difference, and it is the
whole of it — the colours on both sides were already right, which is why
Phase 722 left the two `hsl` pairs in the ledger.

## What changed

`src/render/BitmapRenderer.cpp`, and nothing else in the engine. A helper
beside `rounded_box_sdf` rounds the two edges of a mapped rectangle and
returns them:

```cpp
struct SnappedEdges { int x0, y0, x1, y1; };

static SnappedEdges snap_edges(const Rect& r) {
    return {static_cast<int>(std::lround(r.x)),
            static_cast<int>(std::lround(r.y)),
            static_cast<int>(std::lround(r.x + r.width)),
            static_cast<int>(std::lround(r.y + r.height))};
}
```

Three places call it: the solid fill of a rectangle without a border radius,
the gradient of that same rectangle, and the border box. The painted size is
the distance between the two rounded edges, so two rectangles that share an
edge in layout share it on the bitmap, and one that spans them covers exactly
what they cover. `lround` rounds a half away from zero, which is what
`std::round` did in the border box; `lround` is used throughout so that the
conversion to `int` is not a narrowing cast of a `double` a second time.

Rounded rectangles are untouched: they are painted through `rounded_box_sdf`,
which asks where a pixel's centre lies, and their `Rect` is passed whole.

## How it was verified

`make reftests`, the oracle of the task, with no network and no reference
engine:

```
$ make reftests
  6/6 controls pass
  502 pairs from 808 pages rendered once each: 313 agree, 189 disagree, 0 could not be graded
  ledger: 189 pair(s) recorded, and exactly those this run
```

Before the change the same command printed `306 agree, 196 disagree` and
`ledger: 196 pair(s) recorded`. With the fix and the seven lines still in the
ledger it printed `313 agree, 189 disagree` and `ledger: 196 recorded, 189
this run — 0 new, 7 fixed`; the seven lines were then deleted from
`tests/wpt-reftests/ledger.txt`, which is the only edit to that file.

```
$ make suite SUITE=tests/suites/736-a-rectangle-is-painted-from-its-edges.cpp
one_suite: 1 suite(s) passed, each alone: a_rectangle_is_painted_from_its_edges
```

`tests/suites/736-a-rectangle-is-painted-from-its-edges.cpp` paints the
geometry of the two-cells-beside-one-cell pages and requires the same pixels
from both, then both axes with fractions that add up, the gradient of a
rectangle over its colour, the border of a box against its background, and an
integer box that must not move. Against the renderer as it stood it stops on
the first assertion, `painted_span(two, 12, 200) == (8, 113)` (it was
`(8, 112)`).

A raster change moves pixels on every page, so the whole corpus was rendered
with the binary before and the binary after, page by page, and compared:

```
844 pages of tests/wpt-reftests (every .html, .xht and .htm of the corpus), 800x600
  759 pages paint the same pixels with both binaries
   85 pages differ, 58,533 pixels of 405,120,000 in all (0.014 %)
       14 of the 85 are the test and the reference page of the seven pairs above
       71 are other pages; 68 of the 85 differ in 1,000 pixels or fewer
  the most: t421-rgb-values-meaning-b.xht and its reference, 5,655 pixels each
```

The other checks of the engine's pixels are unchanged: `make test` (757
suites, every suite of the build) and `make render-conformance` (`73/75` and
`41/41` pages match their reference pixels, canvas self-test `5/5`,
`45016/45016` canvas checks).

## What is still open

- **A pixel's coverage is still all or nothing.** `snap_edges` decides which
  pixels a rectangle touches; it does not paint the edge pixel in proportion
  to how much of it the rectangle covers. The corpus is `css-color` and
  `css-backgrounds`, where the references are hard-edged, and the seven pairs
  here pass without it; a page that scales a border to a fraction of a pixel
  would not. Anti-aliased rectangle edges are a rasteriser of their own.
- **`DrawShadowCommand` has no spread.** It is not a rectangle: `box-shadow`
  is parsed without its spread, `inset` or a second shadow
  (`src/css/StyleResolver.cpp`), and the twelve `box-shadow` pairs of the
  ledger are a different task from this one. Their `StyleResolver.cpp` is not
  in this pull request's files.
- **`README.md` still says "`hsl()` refusing to clamp an out-of-range
  component (5)"** on the reftest row, and counted the two pairs this phase
  removed. The file is not in this pull request's files (#721 held it when
  Phase 722 looked).
