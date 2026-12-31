# Finding 1741 — the block size was not in either reader of a container query, so a feature of that axis was never evaluated

**Severity:** medium. Valid CSS painted the wrong colour: `@container
(min-height: 100px)` did not apply inside a `container-type: size` container
whose height made it true, and an `or` beside a block feature that was true did
not apply either. A page that sizes a container and asks a query against its
height got the rule it asked for only when the answer happened to be false by
other means. `getComputedStyle` answered the same wrong colour, so a script that
read the style was misled as well. No crash, no leak, nothing a page could not
see for itself.

**Found in:** Phase 876 (#876, Whimbrel), which read a container query's prelude
whole and made a condition whose query has a feature the engine cannot evaluate
unknown as a whole; it left the block size out of both readers. Made row 132.

## Where it came from

Phase 876 gave `ContainerCondition` a `block_axis` flag on each leaf and gave
`container_condition_known` and `container_condition_result` the block size to
read — but no reader passed it, because no reader had it. `container_condition_known(q.condition)`
was called with the default `block_known = false`, so a block feature was unknown
by construction; `container_condition_result` was called with the defaults too.
The cascade's `query_container_inline_size` walked ancestors for the nearest
query container and read only its inline size (`fast_width_px`);
`getComputedStyle`'s `query_container_width_px` did the same from the block.
Neither had a `fast_height_px` to read the block size with, and neither selected
the query container the way CSS Conditional 5 §5.4 does — with a block feature in
the query, an `inline-size` ancestor is not a valid query container and must be
passed over for an outer `size` one.

## Why it survived

- **The two readers agree, so a case that only one of them was wrong for never
  showed.** Both called the same two functions with the same defaults, so a block
  feature was unknown in both. A page read only through `getComputedStyle`, or
  only painted, would see the same wrong answer.
- **The suite of Phase 876 pinned the fault as the standard's answer for an
  `inline-size` container.** Its last two block rows use an `inline-size`
  container, where "not a valid query container" is the correct answer — the
  same answer the fault produced everywhere. The `size` container, where the
  answer differs, was not in the suite.
- **`height: auto` is indefinite, and that is easy to get wrong.** A first
  reading of the mirror of `fast_width_px` resolves `height: auto` to the
  containing block's height the way `width: auto` resolves to the containing
  block's width. That would make a block feature evaluate against a definite
  value where the standard says no query container is selected. The mirror is
  correct only where the two axes agree; the block axis differs, and the
  suite's "a `size` container with no height" row pins the difference.

## What it took

- `fast_height_px` beside `fast_width_px` in the cascade
  (`src/css/StyleResolver.cpp`), the block-axis mirror: a length as written, a
  percentage of the containing block's own block size, each resolved up the
  tree, the initial containing block being the viewport; -1 for `auto` and what
  it cannot read (indefinite).
- `query_container_sizes` beside `query_container_inline_size`, which selects
  the query container the way CSS Conditional 5 §5.4 does — an `inline-size`
  ancestor is passed over when the query has a block feature — and returns both
  sizes, cached apart from a query that does not need the block.
- `container_condition_has_block_axis` in `include/litebird/css/StyleSheet.hpp`,
  which says whether a condition asks for the block axis; both readers use it to
  decide the selection and whether to read the block size.
- `container_queries_match` and `container_rule_evaluates` pass
  `block_known`/`block_size` through to the two `container_condition_*`
  functions, and `block_query_container` beside `inline_query_container`
  (`src/js/DomStyleBindings.cpp`) makes the `getComputedStyle` walk select the
  same container.
- The suite of Phase 1741, which reads both readers of every case.

## The lesson

A `ContainerCondition` carried the whole answer — a leaf knows whether it asks
for the block axis, and the two evaluation functions take the block size — and
the readers did not. The shape was there; the wiring was not. When a data
structure grows a field to carry a fact and the functions that consume it take
that fact as a parameter, the fact still has to reach them: check every caller,
in every reader, not only the structure that defines it.
