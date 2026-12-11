# A feature of the block size in a container query is not evaluated, even on a `size` container

**Done in Phase 951** ([phase](docs/phases/951-a-block-size-container-feature.md),
[finding](docs/findings/951-a-block-feature-was-never-asked.md)).
`@container (min-height: 100px)` now applies in a container with
`container-type: size; width: 500px; height: 500px`, and so does
`@container (min-width: 400px) or (min-height: 100px)` there; the repro below
paints `rgb(1, 2, 3)`, and so does `getComputedStyle`. The axis decides which
containers are eligible — an `inline-size` container still declines every
block-axis feature, and an operand beside a true inline one does not make it
apply — and a `size` container with no declared height answers *unknown*
rather than evaluating against zero. New:
`tests/suites/951-a-block-size-container-feature.cpp`, red on the build before
(12 of 22 cases) and green after. What is still open is now in the phase file:
the block size read is the *declared* one, so a container whose height comes
from its content is unknown on that axis.

**What was open:** `@container (min-height: 100px)` did not apply in a container
with `container-type: size; width: 500px; height: 500px`, where the standard
says it does, and neither did `@container (min-width: 400px) or (min-height:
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
