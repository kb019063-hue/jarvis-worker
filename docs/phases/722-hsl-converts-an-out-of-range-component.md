# Phase 722 — `hsl()` converts an out-of-range component; only a negative saturation is clamped

**Finding:** [`docs/findings/722-hsl-converts-an-out-of-range-component.md`](../findings/722-hsl-converts-an-out-of-range-component.md)
**Task:** [`docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md`](../tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md),
the `hsl()` family of finding 714: five pairs of `tests/wpt-reftests/ledger.txt`

## What landed

| file | |
| :--- | :--- |
| `src/common/Color.cpp` | `parse_hsl_func` clamps only a negative saturation; `hsl_saturation`, `hsl_lightness`, `srgb_in_gamut` and `store_absolute_hsl` beside it |
| `tests/suites/722-hsl-converts-an-out-of-range-component.cpp` | one suite: the three reference colours, the negative saturation, what was already right |
| `tests/wpt-reftests/ledger.txt` | the three fixed pairs deleted (199 lines → 196) |

## What changed

CSS Color 4 §7.1 clamps one component of `hsl()` at parsed-value time — a
saturation below 0% — and converts the rest as written. The parser clamped
both saturation and lightness to `[0, 100]`, so `hsl(60deg, 5701%, 100.96%)`
was white where the vendored reference page paints (143, 165, 255).

`hsl_saturation()` and `hsl_lightness()` now do what §7.1 says, for a finite
value. `store_absolute_hsl()` then decides what the colour is from its
conversion: inside the sRGB gamut an absolute `hsl()` stays the legacy HSL
colour it was, and outside it the colour is kept as the sRGB triplet it
converts to, with `legacy_srgb = false`. That last part is what makes the two
spellings agree: `to_srgb8()` gamut maps a non-legacy out-of-gamut colour
instead of clipping it, and `serialize_computed()` writes `color(srgb …)`,
which is what `color(srgb 0.462304 0.462304 1.556896)` gets. A value that is
not finite keeps the old clamp, so no NaN reaches a pixel. The relative-colour
path and the `none` path are unchanged.

## How it was verified

`make reftests` (no network, no reference engine) and `make verify-color`, the
two oracles of this task:

```
$ make reftests
  502 pairs from 808 pages rendered once each: 306 agree, 196 disagree, 0 could not be graded
  ledger: 196 pair(s) recorded, and exactly those this run

$ make verify-color
CSS Color 4/5 space matrix:  180/180 passed (max normalized error 5.04e-08)
CSS Color 4 §13.2 gamut map: 13/13 passed
WPT Color 4/5 valid vectors: 152/152 passed
WPT Color 4/5 invalid rules: 67/67 passed
```

`make reftests` printed `303 agree, 199 disagree` before the change. The suite,
`make suite SUITE=tests/suites/722-hsl-converts-an-out-of-range-component.cpp`,
passes; its first run, against the parser as it stood, stopped on the first
`hsl(60deg, 5701%, 100.96%)`.

## What is still open

The other two pairs of the family, `hsl-clamp-negative-saturation` and
`hsla-clamp-negative-saturation`, keep their lines: their colours were already
right, and what differs is one pixel column where two table cells painted
beside each other end one pixel short of one cell that spans them. The finding
names the line of the renderer that does it.
