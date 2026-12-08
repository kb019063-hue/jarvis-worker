# Phase 917 — a logical inset moves the box, in cascade order and every writing mode

**Finding:** [`docs/findings/917-a-logical-inset-was-computed-and-never-moved.md`](../findings/917-a-logical-inset-was-computed-and-never-moved.md)

The row ([`docs/tasks/873-a-logical-inset-moves-no-box.md`](../tasks/873-a-logical-inset-moves-no-box.md))
carried the landing session's trial of eight boxes against jsdom 31 and
Chromium 158 (`main` at `966c74d`, 7 December 2026): six of the eight
*computed* as the references do — Phase 789 had done that part — and three
things were open.

1. **Layout read none of them.** `position:relative;
   inset-block-start:7px; inset-inline-start:3px` computed `top: 7px;
   left: 3px` and the box stayed where static flow put it (8, 8 in the
   landing session's page; the standard said 11, 15). The cascade had no
   branch for the logical names at all: they were on the known-property
   list and dropped on the floor, and `getComputedStyle` answered from the
   declaration map beside it.
2. **A logical inset written after its physical partner lost.**
   `top: 9px; inset-block-start: 2px` computed `top: 9px`; both references
   say `2px` — the two declarations name one value, and the later one wins
   (CSS Logical 1 §4, the logical property groups). The other order was
   already right.
3. **A vertical writing mode was not mapped.** `writing-mode: vertical-rl;
   inset-block-start: 7px; inset-inline-start: 3px` computed `right: 7px;
   top: 3px` in jsdom and all four `auto` here. Phase 789's mapping said
   `horizontal-tb` only.

## What changed

- `include/litebird/css/StyleResolver.hpp`: one member on `ComputedStyle`
  — `writing_mode`, the computed `writing-mode` lowercased (default
  `horizontal-tb`). No layout pass reads it: the engine lays every mode as
  horizontal. It exists because the side a logical inset names is read off
  it *as the cascade applies the declaration*, and it joins the parent
  copy, `ComputedStylePool::inherited_only` and `hash()` with the rest of
  the style.
- `src/css/StyleResolver.cpp`:
  - `apply_longhand` takes `writing-mode` (the known keywords, `initial`
    back to `horizontal-tb`, `inherit`/`unset` keeping the parent's copy),
    and the four logical inset longhands now share the branch with
    `top`/`right`/`bottom`/`left`: a logical inset is mapped to the
    physical side it names — `inset_physical_side`, the same side table
    the read path uses, block axis from the writing mode and inline axis
    from the direction — and written into *the same fields*, in cascade
    order. That single fact is what makes both open items 1 and 2 fall
    out: layout reads `has_top`/`top` as it always did, and whichever of
    the two spellings was applied later holds the side.
  - `expand_shorthand` expands `inset-block` and `inset-inline` (one or
    two values) to their logical longhands, so the shorthands travel the
    same path.
  - `defers_its_percentage`'s box-length list gains the four logical
    longhands, so `inset-block-start: calc(10% + 4px)` splits its share
    the way `top` does.
  - `resolve_style` settles `writing-mode` and `direction` *before* the
    block is applied (the same pre-settlement custom properties and
    `font-size` already have): the mapping during the loop then uses the
    mode and direction the element ends up with, wherever in the block
    they were written. `all` covers `writing-mode` in that pre-pass, as
    CSS Cascade 5 §2 has it covering everything but `direction`,
    `unicode-bidi` and custom properties — and `writing-mode` joins
    `all_longhands` for the same reason.
- `src/js/DomStyleBindings.cpp`: `computed_longhand`'s inset block
  replaces Phase 789's horizontal-only, physical-with-no-declaration
  reading with the rule Phase 809 gave the margins and padding:
  `inset_partner` maps either spelling to the other in *any* writing
  mode, and the entry whose declaration was applied last answers both
  names. Item 3 is the partner table reaching the vertical modes; item 2
  is the `cascade_order` comparison it already had beside it for
  `margin-*`.
- `src/layout/LayoutBox.cpp`: **unchanged**, and that is the point —
  every reader of `top`/`right`/`bottom`/`left` (the relative offset in
  normal flow, in flex, in grid; the absolute solver) reads fields the
  cascade now fills from either spelling.

## The suite

`tests/suites/917-logical-insets-move-the-box.cpp`, one TEST in two
halves. The computed half loads a page in `TestPage` and reads
`getComputedStyle` the way suite 789 does, against the landing session's
reference numbers: the logical-only horizontal case (7px/3px and their
physical partners), `top:9px` after `inset-block-start:2px` answering
`2px` (and `9px` the other way round), and the vertical-rl case
computing `right: 7px; top: 3px` with the logical names keeping 7 and 3.
The layout half parses the same declarations at a 800×600 viewport with
the body at margin 0 and reads each box's content edge, where the static
position is known by construction: the relative pair (3, 7), the
`inset-block`/`inset-inline` shorthands at (+5, +3) over their static
40, both orders of `top:9`/`inset-block-start:2` (y 42 and y 69 — the
later declaration's pixel), vertical-rl at (−7, 83), the physical `inset`
shorthand control at (8, 105), and an absolute logical twin and physical
twin landing on the same pixel — `p`'s origin + (290, 15) by the formula
`400 − 10 − 100` and `40 − 5 − 20`.

- `make suite SUITE=tests/suites/917-logical-insets-move-the-box.cpp`
  → `1 suite(s) passed`.
- The control: with `inset_physical_side` forced to `"bottom"` and
  `inset_partner` made to answer nothing, the run ends on signal 6 at
  the first computed assertion (`cs("hor", "top") == "7px"`) — the suite
  fails on both halves' fix, not on one.
- Neighbours first: suites 781, 789 and both 809s pass unchanged — the
  Phase 789 answers are a subset of the new rule, and the margin/padding
  rule it copies was not touched.
- `make -j2 test` → **All 879 engine test suites passed**, cross-origin
  114 checks 0 failures.
- `make conformance` 1973/1973, `make js-conformance` 1154/1158,
  `make dom-conformance` 678/678, `make url-conformance` 1188/1188 —
  the scores this phase's files can move, none of them moved.
- `python3 tools/ci/check_suites.py` ok; `python3 tools/ci/check_docs.py
  --base origin/main` 0 failures.

## Still open

- **The engine still lays every writing mode as horizontal.** The inset
  mapping in a `vertical-rl` block is right — the box moves the way the
  references move it — but the text inside does not turn: that is the
  writing-mode row, not this one.
- **A percentage or `calc()` through a logical spelling** reaches the
  same `inset_percent`/`calc_parts.inset` fields the physical spelling
  writes (the box-length list splits the share), and no reference
  measured it; the suite asserts lengths only, where the references did.
- **Logical margins and padding do not move a box either** — the same
  gap this phase closed for insets, on `margin-block-start` and kin, for
  which Phase 809 measured the computed values only. Not this row; it
  wants its own measurement before it wants a fix.
- The `dir` attribute's hint and a logical inset on the same element:
  `direction` is settled in the pre-pass from declarations only, and the
  attribute path is untouched — as it was.
