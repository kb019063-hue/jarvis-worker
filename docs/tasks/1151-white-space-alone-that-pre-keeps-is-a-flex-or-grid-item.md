# White space alone that `white-space: pre` keeps is a flex or grid item

Found by the landing session on 16 December 2026 on the page that tried
#1135 (a grid container lays its own text out at its `line-height`;
Greenshank), and older than it: `main` at `e259f78` answers so without
#1135.

A run of a flex or grid container's own text that holds only white space
is not rendered, whatever `white-space` says (CSS Flexbox 1 §4, CSS Grid
1 §4). On `main` such a run is an item when `white-space` is `pre` or
`pre-wrap`, and takes a row or a place.

| asked: the height of the container, a font of 16px | Chromium 158 | on `main` |
| :--- | :--- | :--- |
| `display: grid; white-space: pre` with one space | 0 | 20 |
| the same with `line-height: 30px` | 0 | 20 |
| the same with `white-space: pre-wrap`; with a line feed for the space | 0; 0 | 20; 20 |
| `display: flex; line-height: 30px; white-space: pre` with one space | 0 | 30 |
| `display: inline-flex`, the same: the height; the top of the next block (the line is 20px) | 0; 20 | 30; 30 |
| `display: inline-grid`, the same | 0; 20 | 20; 20 |

The last line has its next block right on `main` only because the item
was 20px high, as the line is.

**Landed with #1135 under the rule of 14 December 2026**
(`docs/rules/landing.md`, "What a pull request shows and did not make").
#1135 lays a grid's own text out at the grid's `line-height`, and the
item that should not be there is then 30px high as in a flex container:
9 lines of the page `gt` are lost at `5b2ae4b`, the top of the block
after an `inline-grid` with `white-space: pre` and one space (6 at a
`line-height` of 30px and 44px, 3 at `line-height: 1`, which stand under
the row `1151-a-line-is-only-as-high-as-the-inline-flex-or-grid-on-it`
too). 18 lines more, the height of such a grid and the block after it,
are wrong on `main` and farther with it: 30 and 44 for 0, where `main`
has 20. The control is the first two lines of the table and the flex
container, on `main`. The page has 1,153 lines; 201 are mended, 16 lost.
The page, the controls and the counts are in the note of 16 December in
#1135 that says it holds.

**Done in Phase 1157** ([phase](../phases/1157-white-space-in-flex-and-grid-containers.md), [finding](../findings/1157-preserved-whitespace-became-a-flex-or-grid-item.md)): `normalize_flex_or_grid_children` in `src/layout/LayoutTree.cpp` drops any whitespace-only child text run not preceded by kept text regardless of `white-space`.

**Still open:** nothing from this row (the `inline-flex`/`inline-grid` strut height of an empty container belongs to `docs/tasks/1151-a-line-is-only-as-high-as-the-inline-flex-or-grid-on-it.md`).
