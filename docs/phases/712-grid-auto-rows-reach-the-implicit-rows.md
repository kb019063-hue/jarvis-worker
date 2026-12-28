# Phase 712 — grid-auto-rows reaches the implicit rows

Task: section 2 of docs/tasks/704-the-reference-engine-laid-out-differently.md,
"`grid-auto-rows` never reaches the implicit rows". The other three sections
(flex weights, grid spans, the UA table spacing) are other pull requests' work
and stay open here. Finding 712.

`grid-auto-rows: 24px` with two implicit rows and a 6px gap made the grid 6px
tall, its items 0px high. On the page of the reference corpus,
`tests/reference/corpus/grid-auto-flow.html`, Chromium makes the grid 54px tall
with the second row at y=30; here the grid was 6px and the second row at y=6.

## What was wrong

`grid-auto-rows` was accepted by the grammar (`grid_auto_tracks`, which the DOM
also uses for `style.gridAutoRows`), and then stored nowhere. `ComputedStyle`
had no field for it, `apply_longhand` had no branch for it, and the layout sized
an implicit row by its content alone. Explicit tracks were right all along, which
is why no test noticed.

## What changed

- `ComputedStyle::grid_auto_rows`: a list of `GridAutoRowDef { min_px, max_px }`.
  `max_px < 0` is `auto`, a track sized by its content and not bounded.
  `max_px == min_px` is a fixed size. The list is in the style hash.
- `StyleResolver::parse_grid_auto_rows()`: the grammar validates and normalises
  the value; the resolver reads its tokens. `auto`, a length (px, em), and
  `minmax(<length>|auto, <length>|auto)` are kept. A percentage or a flex value
  is `auto` for now. A value the grammar refuses is a dropped declaration, so the
  value it had stays. `initial` and `unset` restore `auto`.
- `LayoutBox.cpp`, the grid row sizing: after the explicit rows, each implicit row
  takes the list entry `(row − explicit rows) mod list length`. It is at least its
  minimum, and at most its maximum when it has one. A fixed row is its length, and
  its content may overflow it, as an explicit track's can.
- `align-content: stretch` grows only implicit rows that are auto. A fixed
  implicit row stays where grid-auto-rows put it.

## Measured

| Page | Before | After |
|---|---|---|
| `grid-auto-flow` (reference harness) | 6 of 6 boxes disagree, worst 102px | 1 of 6, worst 102px |
| grid height | 6px | 54px (Chromium 54px) |
| first item of the second row, y | 6px | 30px (Chromium 30px) |

The remaining box is `#e`, which spans two columns: 96px here and 198px in
Chromium. That is section 3 of the task (a spanning item is given its first
track), so `grid-auto-flow` stays recorded, at 1 box. `tests/reference/ledger.json`
has that one line changed, from 6 to 1; `grid-tracks` and `table-ua-spacing` are
unchanged.

`make reference-diff`: 23 pages agree with Chromium, and 18 boxes disagree in all, where 23 did before.

## Verification

- `make -j2 suite SUITE=grid_auto_rows_sizes_the_implicit_rows`: passes. With the
  original three files restored it fails at line 36, the reference page's case.
- `make -j2 test`: exit 0 (731 PASSED lines).
- `make -j2 wpt`: 9570/9824 subtests, as before; `css-grid` and `css-flexbox` run.
- `make -j2 render-conformance`: exit 0. Reftests 73/75 with the two recorded
  failures, 41/41, canvas 45016/45016.
- `make reference-diff`: exit 0; `--write` changed only the `grid-auto-flow` line.

## Still open

- `grid-auto-columns` has the same shape (the list is never read for implicit
  columns). It is not in this change, and it was not measured.
- A `fr` track in `grid-auto-rows` is sized by its content here, and a percentage
  is `auto`. Both need a definite container height to resolve, which this layout
  does not yet pass to row sizing.
- `inherit` on `grid-auto-rows` is refused and so ignored. The property is not
  inherited, so `inherit` should take the parent's value; it does not yet.
- The `grid` shorthand does not expand to `grid-auto-rows` (it is not expanded to
  any longhand in the layout path).

## Files

`include/litebird/css/StyleResolver.hpp`, `src/css/StyleResolver.cpp`,
`src/layout/LayoutBox.cpp`, `tests/suites/712-grid-auto-rows-reaches-the-implicit-rows.cpp`,
`tests/reference/ledger.json`, `docs/tasks/704-the-reference-engine-laid-out-differently.md`,
`docs/findings/712-the-implicit-rows-had-no-size.md`
