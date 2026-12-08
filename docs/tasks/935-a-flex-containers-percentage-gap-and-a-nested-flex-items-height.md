# A flex container's percentage `gap` is not a share of its width, and an item of a flex container that is itself a flex item has no height

Measured on 8 December 2026 by the landing session against Chromium 158,
`main` at `3b6e1d5` (with Phase 921, which made a flex item's percentage
margin and padding shares of the container's width: 21 of 26 boxes of the
same page mended, none lost). Two boxes are left, and both were wrong before
it. Each container is in a `<div style="width:400px">`.

| the page | the box here: left, top, width, height | Chromium |
| :--- | :--- | :--- |
| `<div style="display:flex;height:20px;gap:5%"><div style="width:50px"></div><div id=b style="width:50px"></div></div>` | `#b`: `55 0 50 20` | `70 0 50 20` |
| `<div style="display:flex;height:20px"><div style="display:flex;width:200px"><div id=c style="margin-left:10%;width:20px"></div></div></div>` | `#c`: `20 0 20 0` | `20 0 20 20` |

The first: `gap: 5%` of a container 400px wide is 20px in Chromium, a share
of the container's own width; here it is 5px, as if of 100. The second: the
inner flex
container is stretched to the outer one's 20px, and its own item is not
stretched to it.

**Still open:** nothing on the two lines.

**Status:** Done in Phase 964 ([phase](../phases/964-a-flex-containers-percentage-gap.md),
[finding](../findings/964-the-unit-the-length-parser-could-not-see.md), PR #964).
`gap: 5%` is kept as a share beside the pixels (`ComputedStyle::gap_percent`,
the way `margin_percent` is) and resolved against the container's own content
width in `layout_flex()` **and** `layout_grid()` — the grid reader shares the
same three fields, and resolving only the flex one would have moved this page's
grid from 55 to 50, away from Chromium's 70. A stretched flex container's own
items are now laid out again against the size it was stretched to
(`width_basis_override`, whose one slot is shared as `-(size + 1)`).

Measured on `main` at `5ada25f`, engine against Chromium 158 through
`tools/reference/`:

| the page | before | after | Chromium |
| :--- | :--- | :--- | :--- |
| the first line of this task's table | `55 0 50 20` | `70 0 50 20` | `70 0 50 20` |
| the second line | `20 0 20 0` | `20 0 20 20` | `20 0 20 20` |
| `display:grid;grid-template-columns:50px 50px;gap:5%` in 400px, second track | `55 0 50 10` | `70 0 50 10` | `70 0 50 10` |

`tests/suites/964-a-flex-containers-percentage-gap.cpp` has 16 assertions, 8 of
them red on the unmodified engine; `make -j2 test` **917/917** with **114/114**
cross-origin and `make reftests` **359 agree, 143 disagree** of 502, the ledger
exactly those — both measured on the merged tree (`main` at `0870c98d` plus
this pull request; 914/914 on this branch's own base, `5ada25f`);
`sizeof(LayoutBox)` 392, under suite 423's 400-byte guard.
