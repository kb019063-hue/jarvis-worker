# A feature of the block size in a container query is not evaluated, even on a `size` container

**Still open:** `@container (min-height: 100px)` does not apply in a container
with `container-type: size; width: 500px; height: 500px`, where the standard
says it does, and neither does `@container (min-width: 400px) or (min-height:
100px)` there. Phase 876 (#876, Whimbrel) reads a container query's prelude
whole and made a condition whose query has a feature the engine cannot
evaluate unknown as a whole (CSS Conditional 5 §5.4: no query container is
selected for it). No reader of this engine has the query container's block
size, so every feature of that axis is one it cannot evaluate. On an
`inline-size` container the answer is already the standard's: the container
is not a valid query container for the feature, and none is selected.

Repro:

```html
<div id=c style="container-type: size; width: 500px; height: 500px"><div id=a>a</div></div>
<style>@container (min-height: 100px) { #a { color: rgb(1,2,3) } }</style>
```

`#a` must paint `rgb(1, 2, 3)`; the engine paints the colour a rule that does
not apply leaves.

## Files

`src/css/StyleResolver.cpp` (`fast_container_type`, `query_container_inline_size`),
`include/litebird/css/StyleSheet.hpp` (`container_condition_known`,
`container_condition_result`, which already take a block size),
`src/js/DomStyleBindings.cpp` (`container_rule_matches`), the suite of Phase
876.

## Described in

CSS Conditional 5 §5.4 (the selection of the query container: an ancestor
that is a valid query container for every feature in the query) and §6.1 (a
size feature is unknown when the container does not support size queries on
that axis); `docs/phases/876-a-container-query-prelude-is-read-whole.md` §5;
Phase 845 and its finding, which left `height`/`block-size` open.

## Note

Two things, not one. The block size of the query container in both readers: a
`fast_height_px` beside `fast_width_px` in the cascade, and
`declared_in(block, "height", …)` in `getComputedStyle`. And the selection:
with a block feature in the query an `inline-size` ancestor is not a valid
query container and is passed over, so `@container (min-height: 100px)`
inside an `inline-size` container nested in a `size` one is answered by the
outer. Measure both readers; the suite of Phase 876 has the shape.
