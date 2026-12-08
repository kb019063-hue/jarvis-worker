# In an `rtl` container a table, a flex container and an absolutely positioned box with no inset stand at the left, and a block with `margin-inline-start` stands where one with `margin-left` does

What is left beside Phase 929, measured on 8 December 2026 by the landing
session against Chromium 158, on `main` at `d0c8f7a` with #929 (61 boxes in
a container 400px wide, where each is: 15 as Chromium has them before it and
47 with it, none lost; a block and the cells of a table whose own
`direction` is `rtl` are right now). Left, top, width, height, each in a
`<div style="direction:rtl">` unless it says otherwise:

| the box | here, with #929 | Chromium |
| :--- | :--- | :--- |
| a `<table>` of two cells, 100px and 60px, with no `direction` of its own: the table | `0 0 160 20` | `240 0 160 20` |
| its first cell | `60 0 100 20` | `300 0 100 20` |
| the same table as `display: inline-table`: its first cell | `60 0 100 20` | `300 0 100 20` |
| a table with `direction: ltr` in the container: its first cell | `0 0 100 20` | `240 0 100 20` |
| `<table style="direction:rtl; margin-left:auto">`, one cell of 100px, in an `ltr` container: the table | `0 0 100 20` | `300 0 100 20` |
| a table with `margin: 0 auto`, one cell of 100px: the table | `0 0 100 20` | `150 0 100 20` |
| `<div style="display:flex; width:100px; height:20px">` | `0 0 100 20` | `300 0 100 20` |
| the container itself `display:flex; direction:rtl`: its first item, 100px wide | `0 0 100 20` | `300 0 100 20` |
| `<div style="position:absolute; width:100px; height:20px">` with no inset, the container `position:relative` | `0 0 100 20` | `300 0 100 20` |
| a block of 100px with `margin-inline-start: 30px` | `300 0 100 20` | `270 0 100 20` |
| `<table style="direction:rtl; width:300px">`, its first cell `width:100px`, the other with no width | `104.4 0 100 20` | `200 0 100 20` |
| `<table style="direction:rtl; width:100%">`, cells of `width:100px` and `width:60px`: the last cell | `0 0 60 20` | `0 0 150 20` |

So: a table is not placed by its container's direction, nor by its own
auto margins; a flex container is not, and the items of an `rtl` flex
container run from the left; the static position of an absolutely
positioned box is the left edge; a block with `margin-inline-start: 30px`
stands where the same block with `margin-left: 30px` does (at 300, and
with `margin-right: 30px` at 270); and a table wider than its cells
ask for does not share the rest out as Chromium does (the last two lines,
which are not about direction).

**Still open:** all of it.
