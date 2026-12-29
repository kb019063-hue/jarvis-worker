# The grid flow was never read, and `auto` was a fraction

**Finding 1661.** Two grid behaviours differed from Chromium 158 on `main` `6a524dd`, both in the
placement and sizing of grid tracks.

**The flow was never applied.** `grid-auto-flow` was a declaration the style resolver recognised and
dropped: `ComputedStyle` had no field for it, and `layout_grid` placed every auto item row by row
from one cursor. `grid-auto-flow: column` therefore placed its items in row order, and an item after
a `span 3` filled the row beneath it instead of back-filling the hole the span left under
`dense`.

**`auto` was a fraction.** `parse_single_grid_track` mapped the `auto` keyword, and the `auto`
maximum of a `minmax()`, to `1fr`. Two consequences were visible. The free space of the grid went to
an `auto` track as to a fraction, so `justify-content: center` and `end` could not place the tracks
at their content width: the engine stretched them evenly. And an explicit `auto` track was excluded
from the content sizing that implicit auto tracks received, so it had no content width of its own.

Measured in Chromium 158 and on the engine before the change, with rectangles relative to the grid
(from `.scratch-next/fg/page2.html` and `page3.html`):

| case | Chromium 158 | engine before |
| :--- | :--- | :--- |
| `grid-template-columns: auto auto; justify-content: center`, widths 30 and 20 | 120, 160 | 0, 150 |
| the same with `space-between` | 0, 280 | 0, 150 |
| `grid-auto-flow: column`, rows 20 20, five items | column 1 holds two, column 2 two, column 3 one | row-major, a third row |
| `grid-auto-flow: column dense`, explicit rows | items fill columns | row-major |
| `grid-auto-flow: row dense`, a `span 3` leaves a hole | the item backfills the hole | goes after the span |

The fix is in `layout_grid` (a column-major branch of the auto-placement pass, and a dense reset of
its cursor) and in the style resolver (the flow field, and `auto` as the -1 maximum of an implicit
auto track). The rest of the layout reads the track list as it always did.
