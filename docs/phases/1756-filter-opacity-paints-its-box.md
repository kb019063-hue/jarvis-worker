# Phase 1756 — `filter: opacity()` paints its box

**Task:** `docs/tasks/1123-scale-clip-path-filter-and-mask-change-nothing-in-the-picture.md` (AGENTS.md row 938)
**PR:** #1756 **Agent:** Gadwall

## What was wrong

`filter: opacity(0)` was parsed by `StyleResolver::parse_css_filters` into
`ComputedStyle::filters` as a `FilterFunction{FilterType::Opacity, amount}` —
and then dropped. The paint path read the `opacity` *property*
(`src/render/PaintCommand.cpp`, `paint_atom`) but never read `s.filters`
anywhere in `src/render/`: a box under `filter: opacity(0)` painted its
background, border, ink and descendants as if the declaration were not there.
That is the `filter: opacity(0)` row of the task's table: Chromium 158 paints
960 pixels of a 960-pixel box, this engine painted all of them.

## What changed

`src/render/PaintCommand.cpp`, two places, both in the paint path:

- **`filter_opacity(s)`** (new helper): composes the `opacity()` functions of
  the filter list into one group opacity, per CSS Filter Effects 1 section
  1.1. Every other function of the list either keeps its input (blur, sepia,
  …) or is not painted yet and contributes nothing; only an `opacity()`
  function moves the group, so a list with none stays at full opacity.
- **`paint_role`**: a filter whose group opacity is below 1 paints the box as
  a stacking context (`PaintRole::OutOfFlow`), the same way the `opacity`
  property does — the element and its descendants composite at one alpha,
  which is what Appendix E's stacking context is for.
- **`paint_atom`**: the group opacity is `min(1, s.opacity * filter_opacity(s))`
  and is pushed as one `PushOpacityCommand`, which the bitmap renderer already
  composites over the viewport (`BitmapRenderer.cpp`'s `PushOpacityCommand`
  group compositing, unchanged). `filter: opacity(a) opacity(b)` multiplies
  the amounts; `opacity(0)`, out-of-range and clamped values, and
  `filter: none` fall out of the same product.

## How it was verified

`tests/suites/1756-filter-opacity-paints-its-box.cpp` (new): whole 240x240
pixel comparisons, box and page over an `rgb(1,2,3)` page, one red 40x24 box
and a green 10x10 descendant as in Phase 1500's suite. It pins, against the
engine's own `opacity` property as the oracle:

1. `filter: opacity(0)` paints nothing, chrome included — equal to `opacity: 0`
   and to the bare page;
2. number and percentage amounts, a list of two `opacity()` functions
   (multiplied), out-of-range values clamped;
3. the filter multiplies the `opacity` property;
4. the group applies to descendants as one layer — the green child sits inside
   the same composite, and `opacity(0)` hides it;
5. a filtered box takes its place in paint order against a later positioned
   sibling, the stacking-context role.

On base `c926798` the suite fails at its first assertion
(`filter: opacity(0)` paints its box whole); with the change all five blocks
pass, `make suite` green.

`docs/findings/1756-the-filter-opacity-was-parsed-and-never-painted.md`
holds the finding; the task file and `AGENTS.md` are updated for the row.
