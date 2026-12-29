# `grid-auto-flow` is ignored, and an `auto` grid track sizes as a fraction

**Done in Phase 1661** ([phase](../phases/1661-grid-auto-flow-and-auto-tracks.md),
[finding](../findings/1661-grid-flow-was-never-read-and-auto-was-a-fraction.md)). The two open items
below are the rows [start and normal](1661-justify-start-and-normal-share-one-value.md) and
[justify-items](1661-justify-items-centres-an-empty-auto-item.md).

**Found by probing ROADMAP row 13** (flexbox and grid layout) against Chromium 158 with rectangle
probes. Two grid behaviours were wrong on `main` `6a524dd`:

- `grid-auto-flow` was never read. The auto-placement filled row by row, so `column` gave the
  row-major order, and `dense` did not back-fill a hole an earlier item left.
- An `auto` track was parsed as `1fr`. `justify-content: center`, `space-between` and `end`
  therefore never distributed the room an `auto` track leaves (the track took its share of the free
  space instead of its content width).

**Still open:** `justify-content: start` and `normal` share one value in the engine, so `start`
stretches auto tracks as `normal` does (Chromium keeps them at their content width). An empty
auto-width item under `justify-items: center` stretches where Chromium centres it at zero width.

## Files

`src/layout/LayoutBox.cpp`, `src/css/StyleResolver.cpp`, `include/litebird/css/StyleResolver.hpp`.

## Described in

CSS Grid Layout 2 §7.7 (`grid-auto-flow`), §8.5 (auto-placement), §7.2.3 (`auto` tracks), §12.6
(the free space of auto tracks), ROADMAP.md row 13.

## Note

Phase and finding are this task's pull request's number.
