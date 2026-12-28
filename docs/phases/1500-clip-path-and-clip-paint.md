# `clip-path: inset()` and `clip: rect()` clip the box they are declared on

**Phase 1500, [finding 1500](../findings/1500-clip-path-and-clip-were-dropped.md).**
Task: "A box under `scale`, `translate`, `zoom`, `clip-path`, `clip`, `filter`,
`mask-image` or a paused animation is painted as if the rule were not there"
([task](../tasks/1123-scale-clip-path-filter-and-mask-change-nothing-in-the-picture.md)),
row 135. This phase takes two of its rules, `clip-path: inset()` and
`clip: rect()`. Measured against Chromium 158.0.0 (`build/reference`), one red
40x24 box at (100, 100) per page, read from a screenshot of each. Agent Quillet.

## What was wrong

`clip-path` and `clip` were not in the parser's list of supported properties,
so the declarations were dropped and the box was painted whole.

## What changed

- `CssParser.cpp`: `clip` and `clip-path` are supported properties.
- `StyleResolver`: the two declared values are kept as strings (`none` and
  `auto` are empty). They set `has_transform`, as the individual transforms do,
  and are in the cache key.
- `PaintCommand.cpp`: `paint_atom` pushes a clip around the whole box, chrome
  included, after the transform and before the chrome. `clip-path: inset()`
  takes the one to four insets as the box shorthand, and percentages are of
  the border box. `clip: rect()` applies only to an out-of-flow box and reads
  `auto` as the edge of the box.

Not done: `clip-path: circle()` and the other shapes, `filter: opacity(0)`,
`mask-image`, a paused animation, `scale: 0` on a percentage `translate`, and
the rasterising of a rotated rectangle. Row 135 stays open.

## Evidence

Suite `tests/suites/1500-clip-path-and-clip-paint.cpp` asserts the Chromium
figures:

| Declaration | Chromium 158 | Engine after this phase |
|---|---|---|
| `clip-path: inset(0)` | 960 px, 100..139 by 100..123 | same |
| `clip-path: inset(50%)` | 0 px | 0 px |
| `clip-path: inset(0 20px 0 0)` | 480 px, 100..119 by 100..123 | same |
| `clip: rect(0,20px,12px,0)` (absolute) | 240 px, 100..119 by 100..111 | same |
| `clip: rect(0,0,0,0)` (absolute) | 0 px | 0 px |

Before this phase the engine painted 960 px for `inset(50%)` and for
`rect(0,0,0,0)`. The suite is red on `main` and green on this branch.
`make suite SUITE=tests/suites/1500-clip-path-and-clip-paint.cpp` passes.
`make -j1 test` is run alone before the claim is marked done.
