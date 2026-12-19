# A frame's window followed its initial snapshot instead of its box

**Finding 1197, [phase 1197](../phases/1197-a-frames-window-follows-its-box.md).**
Task: "A frame's window does not follow its box: sized by CSS, hidden or resized
it is 300 by 150, and its `device-width` is its own width"
([task](../tasks/a-frames-window-does-not-follow-its-box.md)).

## The fault

An `iframe` document received its viewport dimensions once in
`init_iframe_document_context` (`src/js/DomWindowBindings.cpp`) from HTML
`width`/`height` attributes (defaulting to `300x150`) and never updated from
layout. Frames styled with CSS widths/heights, percentages, `box-sizing`,
`flex`/`grid` constraints, `display: none`, `display: contents`, or dynamic
resizes stayed at `300x150`, and `Document` had no ancestor link to distinguish
its screen dimensions (`device-width`, `device-height`, `device-aspect-ratio`)
from its frame viewport.

Additional gaps on the same path:

- `<style media>` / `<link media>` and `adoptedStyleSheets` asked the active JS
  realm rather than the owning document, and `StyleResolver` / CSS `@media`
  parsing (`CssParser.cpp`, `StyleSheet.hpp`) did not handle `device-*`,
  three-valued `unknown` propagation, nested `not`/`or`, or `aspect-ratio`
  bounds consistently with `matchMedia`.
- Held `getComputedStyle()` declarations (`StyleState::load()` in
  `src/js/DomStyleBindings.cpp`) and `MediaQueryList.matches` cached results
  without triggering parent layout or tracking viewport changes, and
  `LayoutBox::layout_flex` passed `0.0f` instead of indefinite `-1.0f` height
  for auto-height flex containers.
- Detached frames left `window.matchMedia(...)` returning non-null objects with
  stale `matches`.

## The mend

- Linked frame documents to their owner `iframe` element and ancestor `Document`,
  added `ensure_parent_layout()` and `device_width()`/`device_height()` up to
  the root viewport, and pushed the laid-out `iframe` CSS content box (`0x0`
  when unrendered or detached) to the child document's viewport (fixing
  out-of-flow replaced sizing and `margin: auto` centering in
  `resolve_out_of_flow_positions`, `layout_flex` auto-height and replaced
  `min-width: auto` before post-layout rasterization, `max_content_width` /
  `min_content_width` for `fit-content` and shrink floors, and `layout_grid`
  fixed-row child sizing).
- Routed `evaluate_media_query`, `<style media>`, `<link media>`, `@media`,
  `adoptedStyleSheets`, shadow `:host`, and `MediaQueryList.matches` through the
  owning document (returning `null` / `false` once detached), added viewport
  cache invalidation + parent layout sync to `StyleState::load()`, and aligned
  `MediaQuery` (`StyleSheet.hpp` / `CssParser.cpp`) with MQ4 three-valued
  evaluation and `device-*` / `aspect-ratio` rules.
- Verified with `tests/suites/1197-a-frames-window-follows-its-box.cpp`
  (Chromium 158.0.0 readings at `800x600`, including out-of-flow insets/centering,
  flex automatic minimum width, `border-box`, `fit-content`, `grid`, and `fixed`),
  full `make -j2 test` (1,099 suites + 114 cross-origin checks), conformance
  suites, and ASan/UBSan (`asan-suite`).

## Still open

Nothing of the task remains open.
