# Phase 1741 — a feature of the block size in a container query is evaluated against the query container's block size

Task: "A feature of the block size in a container query is not evaluated, even
on a `size` container"
(`docs/tasks/876-a-block-size-feature-in-a-container-query.md`; its row is struck
in this pull request). Found in Phase 876 (#876, Whimbrel). Finding 1741; agent
Takahe.

## 1. What was wrong

Phase 876 read a container query's prelude whole: a `not`, a container's name,
`and`, `or`, parentheses and the size features it knows are all read, and a
condition whose query has a feature the engine cannot evaluate is made unknown
as a whole, which never applies (CSS Conditional 5 §5.4: no query container is
selected for it). What the engine could not evaluate was the block size. No
reader of a container query had the query container's block size, so every
feature of that axis — `(min-height: …)`, `(max-height: …)`, `(height …)`,
`block-size`, `height` — was one it could not evaluate, and a rule inside such a
condition did not apply where the standard says it does.

In a container `#c { container-type: size; width: 500px; height: 500px }` with a
`div#a` in it and the rule `#a { color: rgb(1,2,3) }` — painted, and as
`getComputedStyle` reads it:

| the rule | must | before | after |
| :--- | :--- | :--- | :--- |
| `@container (min-height: 100px)`, a size 500 container | apply | `rgb(0, 0, 0)` | `rgb(1, 2, 3)` |
| `@container (min-height: 600px)`, a size 500 container | not apply | `rgb(0, 0, 0)` | `rgb(0, 0, 0)` |
| `@container (min-width: 9000px) or (min-height: 100px)`, size 500 | apply | `rgb(0, 0, 0)` | `rgb(1, 2, 3)` |
| `@container not (min-height: 100px)`, size 500 | not apply | `rgb(0, 0, 0)` | `rgb(0, 0, 0)` |
| `@container not (min-height: 600px)`, size 500 | apply | `rgb(0, 0, 0)` | `rgb(1, 2, 3)` |
| `@container (min-height: 100px)`, an `inline-size` container | not apply | `rgb(0, 0, 0)` | `rgb(0, 0, 0)` |

The block feature on an `inline-size` container was already the standard's
answer — the container is not a valid query container for it, so none is
selected — and stays so.

## 2. The two readers, and what each had

The engine reads a container query in two places, and both had to be given the
query container's block size. `StyleSheet.hpp` already carried the shape of the
answer: `container_condition_known(condition, block_known)` and
`container_condition_result(condition, inline_size, block_known, block_size)`
take the block size, and a `ContainerCondition`'s leaf records `block_axis` —
the parser already marks a block feature. What was missing was the reader
passing it, and the size.

**The cascade** (`src/css/StyleResolver.cpp`, `container_queries_match`,
`query_container_inline_size`). It walked ancestors for the nearest query
container and read its inline size with `fast_width_px`; it called
`container_condition_known(q.condition)` with no block size and
`container_condition_result(q.condition, container_inline)` with none, so a
block feature was unknown by construction. Added beside `fast_width_px` is
`fast_height_px` — the mirror on the block axis: a length as written, a
percentage of the containing block's own block size, each resolved up the tree,
the initial containing block being the viewport; and a new
`query_container_sizes` that selects the query container the way the standard
does and returns both sizes. The selection is the second half of the fix: with a
block feature in the query, an `inline-size` ancestor is not a valid query
container and is passed over, so an outer `size` one answers (CSS Conditional 5
§5.4, §6.1).

**`getComputedStyle`** (`src/js/DomStyleBindings.cpp`, `container_rule_evaluates`,
`query_container_width_px`). It walked the ancestors the same way, read the
inline size from the block, and passed no block size. Added beside
`query_container_width_px` are `query_container_height_px` (the block-axis
mirror) and `block_query_container`, which says whether a container supports
block-size queries (`container-type: size`), so the walk selects the same
container the cascade does.

## 3. The block size, and when it is not definite

A `size` container supports queries on both axes, but only against a block size
the container actually has. `height: auto` leaves the block size **indefinite**,
and a size query against an indefinite size is one no query container is
selected for: the condition is unknown and the rule does not apply. This is the
one place the block-axis mirror of `fast_width_px` differs from it. An inline
size `auto` is the containing block's width — definite for a block box, so
`fast_width_px` resolves it. A block size `auto` is the box's content, which is
not definite, so `fast_height_px` and `query_container_height_px` answer -1 for
it (and for `min-content`, `max-content`, `fit-content` and what
`parse_length` cannot read), and the condition is unknown. A declared length, or
a percentage of a definite containing-block height, is definite and is read.

## 4. The suite

`tests/suites/1741-a-block-size-feature-in-a-container-query-is-evaluated.cpp`
reads both readers of every case — the cascade that layout and paint use, and
the one behind `getComputedStyle` — and asserts they agree with the standard: the
task's repro and its `or`, the `and` and `not` of a block feature, the
`min`/`max`/`height` operators and the range syntax, the block feature on an
`inline-size` container and on a `size` container with no height, the smaller
`size` container, the selection of an outer `size` container past an inner
`inline-size` one (with the inline feature answered by the inner), a named
container's type, the `container` shorthand, and a percentage block size.
