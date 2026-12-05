# Finding 820 — container queries were parsed but never applied

Status: **resolved** for `width`/`inline-size` min/max in `px` since Phase 820 (CSS Containment Level 3 §3-4, `docs/phases/820-container-queries-evaluate-inline-size.md`). What is still open is below.

## The finding

`@container` was listed beside `@import`/`@charset` in the “Skip other @rules” comment and met `skip_at_rule_remainder` — no inner style was ever kept. `container-type` was already in the allowed-property set (Phase 468 left `direction`/`unicode-bidi`'s list covering it), and `make_calc_context` in `DomStyleBindings.cpp` already walked ancestors for `cqi` units, but `StyleResolver` had no `container_type` member and no ancestor walk, so the same declaration meant something in one place and nothing in the cascade:

| declaration | `cqi` path (`DomStyleBindings`) | cascade path (`StyleResolver`) before 820 | after 820 |
| :--- | :--- | :--- | :--- |
| `container-type: inline-size` on `#container` | nearest query container found | no `container_type` field | `ComputedStyle::container_type` |
| inside `@container (min-width: 400px)` | `cqi` would read 500px | rule skipped | `container_queries_match` reads 500px |

Chromium 158 and jsdom 31 agree that inside a 500px query container `#target` is `rgb(1,2,3)` for `(min-width: 400px)` and `rgb(9,9,9)` for `(max-width: 399px)`; the engine gave `rgb(0,0,0)` for both.

## What the first phase does not do

Only `width`/`inline-size` min/max in `px` are implemented — `height`/`block-size`, `aspect-ratio`, style queries (`style(color: red)`), named containers (`@container sidebar`), and `cqb`/`cq*` length percentages are out of scope. A bare `@container` with no condition is treated as “any container”. The query container's inline size is the computed `width` in px; if the width is `auto` or a percentage, the query does not match (no layout-time definite size). Nested `@container` levels are ANDed; commas inside one prelude are handled by `parse_media_query`'s alternatives but not yet named.

## How it was verified

`tools/computed/corpus.py` does not ask container queries — the phase's own suite `tests/suites/820-container-queries-evaluate-inline-size.cpp` is the oracle for now, cross-checked by the ad-hoc renders listed in the phase: every case has a bite-proof failure when the resolver check is stashed.
