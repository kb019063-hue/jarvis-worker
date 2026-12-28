# Finding 1273 — a flex item's block child was laid out at the flex container's width, and a float in an item was not contained in its height

**Status: fixed** for the row's question: the item's contents stand at the
item's own size, and a float in an item is contained by it. What is left is
what the phase found and did not do: a table item keeps the probe's
contents (`layout_table` works its width out of its columns, and laying a
table out again is a second table layout, not a second line of the same
one), a float in a *grid* item is row 107's question with Phase 1226 beside
it, and `display: inline-flex` with a float answers a host height of 0
against Chromium's 10px — untouched here, and row 1160's.

**Severity:** in a block 800px wide (`font: 16px/20px monospace`, the row's
`host`), a flex item that Chromium 158 sizes at 38.53px held a block child
800px wide here: the item was laid out at the probe (the container's width
split across its items), the flex algorithm then wrote its final main size
onto the box, and nothing laid the contents out again. The same stale probe
gave a `width: 100%` child 800px against 38.53px, a `width: 50%` child 406px
against 25.27px, a 40% child of a nested flex item 67.6px (one line) against
43.78px (two lines), and an item holding a 10px by 25px float 48.53px by
20px against 48.53px by 25px — a flex item establishes an independent
formatting context (CSS Flexbox 1 §4), so its floats are its own and its
height grows to them, which `establishes_bfc()` in
`src/layout/FloatTableLayout.cpp` did not answer for a child of a flex
container. A host with `justify-content: flex-end` justified its items in
the probe's width and stood them outside its own box (260px against 0px).

**Found by:** the landing session's task row, measured on 11 December 2026
on this pull request's head and on `main`; the row was open on `main`
(`0af84bab`) when this pull request claimed it. This is that pull request.

**What changed:** `layout_flex` in `src/layout/LayoutBox.cpp` lays an item
out again at the final main size the flex algorithm gave it, with its
declared `width` given up to that answer (`width_basis_override` and
`ignore_own_width`, saved and restored around the second layout, and
`mark_subtree_needs_layout` so the layout cannot early-return), and
`establishes_bfc()` answers for an in-flow child of a flex container. The
width clamps answer an over-constrained `min-width`/`max-width` pair as the
height clamps and CSS 2.1 §10.4 do (the maximum first), which is what keeps
a shrunk item's second layout at the width the algorithm gave it. The phase
is [`docs/phases/1273-a-flex-items-block-child-is-laid-out-at-the-flex-containers-width.md`](../phases/1273-a-flex-items-block-child-is-laid-out-at-the-flex-containers-width.md).

**Measured:** against Chromium 158.0.0 on 20 December 2026, beside the
binary of `0af84bab` (built for the control) and of this branch's head, on
the suite's page of 14 rows. On the head, 14 of 14 rows answer as Chromium;
on `0af84bab`, 7 of the 14 do — the seven that differ are the three
`flex-grow` second items, the float row's two heights, and the
`justify-content: flex-end` host's second item. The suite is
`tests/suites/1273-a-flex-items-block-child-is-laid-out-at-the-flex-containers-width.cpp`
and runs with
`make -j2 suite SUITE=tests/suites/1273-a-flex-items-block-child-is-laid-out-at-the-flex-containers-width.cpp`;
`make -j2 test` exits 0 with 114 cross-origin checks at 0 failures. The
row's own measurement pages (`r66`, `r105`, `r106`, `r106b`) answer every
reading as Chromium on the head.
