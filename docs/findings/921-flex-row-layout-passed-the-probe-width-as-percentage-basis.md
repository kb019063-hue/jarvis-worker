# Flex row layout passed the probe width as the percentage basis

**Finding 921.** In `LayoutBox::layout_flex()` (`src/layout/LayoutBox.cpp`), the
initial row pass lays out each in-flow flex item by passing `child_avail_w` —
`cs.width` when the item declares a definite width, `dimensions.content.width`
when it is `inline-block`, and `dimensions.content.width / in_flow.size()`
otherwise — without setting `child->width_basis_override`. Inside
`LayoutBox::resolve_percentages()`, `width_basis` defaults to `containing_width`
whenever `width_basis_override < 0.0f`, so `child_avail_w` became the percentage
basis for the item's own margins, paddings, `width`, `min-width`, `max-width`,
and `calc()` percentages.

```cpp
// src/layout/LayoutBox.cpp, layout_flex() row pass, before
float child_avail_w = (cs.width >= 0.0f)
                          ? cs.width
                          : (cs.is_inline_block() ? dimensions.content.width
                                                  : (dimensions.content.width / in_flow.size()));
child->layout(child_avail_w);
```

That made a 5% margin or padding on a `50px` item in a `400px` row container
resolve to `2.5px` instead of `20px`, on a `200px` item resolve to `10px`
instead of `20px`, and on each of two `width: 50%` or `flex-basis: 50px` items
resolve against `200px` (`400 / 2`) instead of `400px`. A single `width: 50%`
item appeared to work only because `cs.width` was still `-1` before percentage
resolution and `in_flow.size()` was `1`, making `400 / 1 == 400`. The column
path already passed `container_cross = dimensions.content.width` and was
unaffected.

**Origin.** The checkout is shallow (history back to `269ea8d`, 2026-12-07), so
the earliest commit introducing `child_avail_w` precedes local history; Phase
710 (`docs/phases/710-flex-grow-is-a-weight-and-flex-basis-is-a-size.md`)
retained the initial probe heuristic when adopting §9.2.3 hypothetical sizing
and recorded that `width_basis_override` (introduced in Phase 29 for table
cells, and used with save/restore in Phase 887 for out-of-flow shrink-to-fit
boxes) was not yet wired into the row pass.

**The fix** saves and restores `child->width_basis_override` around
`child->layout(child_avail_w)` with `dimensions.content.width` (including `0.0f`
for a `width: 0px` container, since `resolve_percentages()` tests `>= 0.0f`).
`child_avail_w` itself is preserved so auto-width text items keep their initial
wrapping heuristic, and because `width_basis_override` is a per-box field rather
than inherited, descendants of a flex item still resolve percentages against the
item's own content width.

**Related observations outside this task.** During probing against live Chromium
158.0.8127.0:

- `margin-inline-start` / `padding-inline-start` percentage values resolve to
  `0` even inside a plain block (unmapped logical box edges in
  `StyleResolver.cpp`).
- A `<span>` flex item's `InlineBox` now shifts to `x=40` (`20` margin + `20`
  padding, up from `5`), while `getBoundingClientRect().left` returns `0`
  (tracked separately as the inline-box rectangle task, `docs/tasks/898-an-inline-box-takes-no-negative-and-no-percentage-margin.md`).
- In the 83-box Chromium 158 comparison page, 80 boxes agreed to `0.00px`; the
  remaining 3 were pre-existing `margin-left: auto` in flex (`1` box) and CSS
  `order` in flex (`2` boxes, both with `20px` percentage margins exact).
- A flex item resized by `flex-grow` does not re-run layout on its children
  (already noted in Phase 710).

Task: `docs/tasks/898-a-flex-items-percentage-margin-is-a-share-of-its-own-width.md`.
Phase: `docs/phases/921-flex-item-percentage-basis.md`.
