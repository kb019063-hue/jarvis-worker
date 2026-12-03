# Finding 722 — `hsl()` clamped an out-of-range component that the reference page converts

**Phase:** [`docs/phases/722-hsl-converts-an-out-of-range-component.md`](../phases/722-hsl-converts-an-out-of-range-component.md)
**Task:** [`docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md`](../tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md)
**Found by:** `make reftests`, the corpus of Phase 714, read through §2 of
[`docs/findings/714-the-engine-disagreed-with-itself-on-199-pairs.md`](714-the-engine-disagreed-with-itself-on-199-pairs.md)

## What was wrong

`parse_hsl_func` in `src/common/Color.cpp` put every saturation and every
lightness into `[0, 100]` at parsed-value time, on the legacy comma path and on
the modern space path alike:

```cpp
const double s = clamp_channel(ps.value, 0.0, 100.0);
const double l = clamp_channel(pl.value, 0.0, 100.0);
```

CSS Color 4 §7.1 clamps one thing there, and says which: *"For historical
reasons, if the saturation is less than 0% it is clamped to 0% at
parsed-value time, before being converted to an sRGB color."* A saturation
above 100% and a lightness outside `[0, 100]` are converted as written, and
the sRGB colour they make can be outside the gamut.

Three vendored pages say the same in pixels. Each writes one colour three
ways — legacy `hsl()`, modern `hsl()` and `color(srgb …)` — and its reference
page paints the `color()` spelling alone:

| page | assertion | the two `hsl()` spellings | what the engine painted | what the reference paints |
| :--- | :--- | :--- | :--- | :--- |
| `css-color/hsl-009.html` | `hsl with l > 100` | `hsl(60deg, 5701%, 100.96%)` | (255, 255, 255) | (143, 165, 255) |
| `css-color/hsl-010.html` | `hsl with l < 0` | `hsl(240deg, 7176%, -0.85%)` | (0, 0, 0) | (136, 151, 0) |
| `css-color/hsl-011.html` | `hsl with s > 100` | `hsl(120deg, 140%, 50%)` | (0, 255, 0) | (232, 255, 228) |

Each pair differed in 18,432 of 480,000 pixels, the two `hsl()` boxes of 192×48
each. With the conversion `c = (1 − |2l − 1|)·s`, `x = c·(1 − |(h/60 mod 2) − 1|)`,
`m = l − c/2`, the three colours are sRGB `(0.462304, 0.462304, 1.556896)`,
`(0.60146, 0.60146, -0.61846)` and `(-0.2, 1.2, -0.2)`: the numbers the
reference pages write.

Two things in the record were wrong about this, and are worth naming because
they point the opposite way to the fix:

- §2 of finding 714 read the first differing pixel — white — as a box *"painted
  as no declaration"*, and concluded that the engine had to clamp. The box was
  painted: the clamped colour of `hsl(60 100% 100%)` is white. The reference
  pages want the conversion, not the clamp.
- `README.md` repeats it — *"`hsl()` refusing to clamp an out-of-range component
  (5)"* — and counts the two negative-saturation pairs in, which are not this
  defect at all (below).

## What changed

`src/common/Color.cpp`, `parse_hsl_func` and three helpers beside it:

- `hsl_saturation()` clamps a finite value only below 0; `hsl_lightness()` does
  not clamp a finite value at all. A value that is not finite keeps the clamp
  it had, so `calc(infinity)` and `calc(-infinity)` paint the nearest end
  rather than a NaN.
- `store_absolute_hsl()` decides what an absolute `hsl()` is from its
  conversion. Inside the sRGB gamut it stays what it was, an HSL colour that
  serializes as `rgb()`/`rgba()`. Outside it, it is kept as the sRGB colour it
  converts to, with `legacy_srgb = false`: the legacy form cannot hold a
  component outside `[0, 1]`, so the colour is gamut mapped by `to_srgb8()`
  (CSS Color 4 §13.2) and serialized as `color(srgb …)` — the same two answers
  the `color()` spelling of the same three numbers gets, which is what the
  reference pages compare against.
- The relative-colour path is untouched, and a `none` component still keeps the
  colour in HSL and out of the legacy set.

## How it was verified

```
$ make reftests
  502 pairs from 808 pages rendered once each: 306 agree, 196 disagree, 0 could not be graded
  ledger: 196 pair(s) recorded, and exactly those this run
```

Before the change the same command printed `303 agree, 199 disagree` and
`ledger: 199 pair(s) recorded, and exactly those this run`; with the fix and the
three lines still in the ledger it printed `306 agree, 196 disagree` and
`ledger: 199 recorded, 196 this run — 0 new, 3 fixed`. The three fixed lines
were then deleted from `tests/wpt-reftests/ledger.txt`.

```
$ make verify-color
CSS Color 4/5 space matrix:  180/180 passed (max normalized error 5.04e-08)
CSS Color 4 §13.2 gamut map: 13/13 passed
WPT Color 4/5 valid vectors: 152/152 passed
WPT Color 4/5 invalid rules: 67/67 passed

$ make suite SUITE=tests/suites/722-hsl-converts-an-out-of-range-component.cpp
one_suite: 1 suite(s) passed, each alone: hsl_converts_an_out_of_range_component_and_clamps_only_a_negative_saturation
```

`tests/suites/722-hsl-converts-an-out-of-range-component.cpp` holds the three
colours of the reference pages, their `color(srgb …)` spellings, the negative
saturation and what was already right.

## What is still open

- **The two negative-saturation pairs are not a colour failure, and stay in the
  ledger.** `css-color/hsl-clamp-negative-saturation.html` and its `hsla` twin
  paint both cells of each row the right gray, before this change and after it:
  38 of 480,000 pixels differ, one pixel in each of 38 rows, the column
  `x = 112`. The two pages lay out identically — table 105.6 wide, cells at
  `x = 8` and `x = 60.8` of 52.8 each, the reference's `colspan=2` cell at
  `x = 8` of 105.6 — and a plain rectangle is painted with each of its four
  numbers truncated on its own (`src/render/BitmapRenderer.cpp`:
  `fill_rect(int(tr.x), int(tr.y), int(tr.width), int(tr.height))`). Two cells
  therefore paint `[8, 60)` and `[60, 112)` where one spanning cell paints
  `[8, 113)`, and the pixel at 112 is the difference. That is a raster change
  in the renderer, which moves pixels on every page the engine paints; it is
  not part of this colour task.
- **`README.md` still says "`hsl()` refusing to clamp an out-of-range component
  (5)"** on the reftest row. The file is not in this pull request's files (#721
  holds it).
