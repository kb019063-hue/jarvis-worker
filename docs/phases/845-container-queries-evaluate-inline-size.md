# Phase 845 — container queries evaluate against the query container's inline size

Task: `docs/tasks/820-container-queries-evaluate-inline-size.md` row “Container queries evaluate against the query container's inline size” — CSS Containment Module Level 3 §3-4. Agent Heron. Finding 845 records what was still open.

## 1. What was wrong

`@container` was skipped as an unknown at-rule (`src/css/CssParser.cpp` `skip_at_rule_remainder`), so no style inside one was ever applied. `container-type: inline-size | size` was accepted by the property-value filter (it rides with `direction`/`unicode-bidi`'s allow-list) but never read during cascade — `StyleResolver` had no `container-type` field and no query-container walk. `src/js/DomStyleBindings.cpp` `make_calc_context` already walked ancestors for `cqi` units, but the same walk did not exist in the resolver.

For `container-type: inline-size; width: 500px` with `@container (min-width: 400px) { #target { color: rgb(1,2,3) } }` both references (Chromium 158, jsdom 31) paint `rgb(1,2,3)`; the engine stayed `rgb(0,0,0)`.

## 2. The change

- **`include/litebird/css/StyleSheet.hpp`**: `Rule` gains `std::vector<MediaQuery> container_queries` beside `media_queries`. The same `MediaQuery` type (min/max width, range syntax) is reused — container `width`/`inline-size` are aliases and parsed the same way.

- **`src/css/CssParser.cpp`**:
  - `BlockFrame` gains `container_len_before` / `added_container_key`; `active_container` / `active_container_keys` parallel `active_media`.
  - `@media` push saves `active_container.size()`, `@supports` and `@layer` do the same, `pop_frame` restores both.
  - New `@container` branch extracts the query part (first `(` to last `)`, so `sidebar (min-width: 400px) and (max-width: 600px)` is kept together; bare name without `(` is an empty always-true query; `style(` is marked `always_false` out of scope), parses it via `parse_media_query`, and pushes the frame with both media and container lengths.
  - `parse_single_media_query` now treats `min-inline-size`, `max-inline-size`, `inline-size` as width aliases, and the range tokenizer accepts `inline-size` as a dimension.
  - The “skip other @rules” comment no longer lists `@container`, and rules copy `active_container` into `rule.container_queries`.

- **`include/litebird/css/StyleResolver.hpp`**: new `enum ContainerType {Normal, InlineSize, Size}` and `ComputedStyle::container_type`.

- **`src/css/StyleResolver.cpp`**:
  - `apply_longhand` handles `container-type` (`inline-size`, `size`, `normal`/`none`, substring fallbacks) and the shorthand `container` (type-only, name ignored per scope).
  - `query_container_inline_size` walks `element->parent()` ancestors, resolving each ancestor's `ComputedStyle` via `resolve_style(ancestor, nullptr)` (which itself re-evaluates any container queries higher up) and returns the nearest `InlineSize`/`Size` ancestor's `width` when definite.
  - `container_queries_match` returns false when there is no query container, skips empty queries (bare `@container`), respects `always_false`, and otherwise delegates to `MediaQuery::matches(container_inline, 0)`. Empty alternatives are not used; each nesting level is its own `MediaQuery` in the vector (AND).
  - Both cascade sites (`cascade_pseudo_element` and the indexed light-DOM path) now check `!container_queries_match(element, rule.container_queries)` after the media check.

## 3. Verification

- `tests/suites/845-container-queries-evaluate-inline-size.cpp` over `DocumentStyles::build_resolver` / `StyleResolver::resolve_style`: 500px hits min-width, 300px hits max-width, no container misses, `size` and `inline-size` aliases, `width >=` and `inline-size >` range syntax, named container ignored but still evaluated, style query never matches, nearest ancestor wins, nested `@container` AND, bare `@container` matches any container, stylesheet-declared container, and `@media` inside `@container`.

- Bite proof: stashing the resolver/container check, the suite fails at the 500px case — `#target` stays black.

- `make -j1` **798 engine test suites passed** (existing).

- `make` binaries and render harness unchanged; no network cases moved.

## 4. What is still open

Only `width`/`inline-size` min/max in `px` (plus the exact aliases above) are required for the first phase — style queries, container names, `height`/`block-size`/`aspect-ratio`, `cqi`/`cqb` percentages, and nested container names are out of scope. The container's inline size is the resolved `width` in px; percentage widths, `auto` fill, and layout-time definite sizes await a layout pass. `height`-based queries are parsed as width's counterpart but not exercised.
