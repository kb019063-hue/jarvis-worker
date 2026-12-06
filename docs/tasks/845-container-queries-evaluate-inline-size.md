# Container queries evaluate against the query container's inline size

**Container queries evaluate against the query container's inline size** — `docs/phases/656-unicode-range-webfonts.md` etc. No implementation.

**Still open:** `@container` is skipped as an unknown at-rule, so no style inside one is applied. The engine already parses `container-type: inline-size | size` as a supported declaration (Phase 468's `direction`/`unicode-bidi` work left it in the table, and `make_calc_context` already walks ancestors for `cqi` units), but never reads it during cascade. The reference for correctness is Chromium 158 and jsdom 31.

Repro:

```html
<div id=container style="container-type: inline-size; width: 500px"></div>
<style>
  @container (min-width: 400px) { #target { color: rgb(1,2,3); } }
  @container (max-width: 399px) { #target { color: rgb(9,9,9); } }
</style>
<div id=target></div>
```

Inside a 500px container, `#target` should be `rgb(1, 2, 3)` in both references; this engine stays `rgb(0, 0, 0)`.

Files: `src/css/CssParser.cpp`, `include/litebird/css/StyleSheet.hpp`, `src/css/StyleResolver.cpp`, `tests/suites/820-container-queries-evaluate-inline-size.cpp`

Described in: CSS Containment Module Level 3 §3-4, `docs/phases/656-unicode-range-webfonts.md` for `container-type` parsing

Note: The query container is the nearest ancestor with `container-type: inline-size` or `size`; if none, the rule does not match. Only `width`/`inline-size` min/max queries in `px` are required for the first phase; style queries and container names are out of scope.
