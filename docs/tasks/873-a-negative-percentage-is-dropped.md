# A negative percentage is dropped: `margin-left: -5%` is 0, and `width: calc(300px - 25%)` is `auto`

A box length keeps its percentage in a field of its own until layout names
the containing block, and the field says "no percentage" with a number below
zero. So a percentage that is below zero is taken for none, and the value it
stands in is lost. Measured on 7 December 2026 by the landing session, `main`
at `966c74d`, in a block 400px wide and 200px high:

| the declaration | here | by the standard |
| :--- | :--- | :--- |
| `margin-left: -5%` | 0 | -20 |
| `margin-left: calc(0px - 5%)` | 0 | -20 |
| `margin-left: calc(100px - 10%)` | 0 | 60 |
| `margin-top: calc(30px - 5%)` | 0 | 10 |
| `padding-left: calc(60px - 5%)` | 0 | 40 |
| `width: calc(300px - 25%)` | 400, as `auto` | 200 |
| `height: calc(100px - 25%)` | 0 | 50 |
| `width: calc(100% - 25%)`, for comparison | 300 | 300 |
| `margin-left: calc(5% - 30px)`, for comparison | -10 | -10 |
| `left: calc(100px - 10%)`, `top: calc(50px - 10%)` on a positioned box, for comparison | 60, 30 | 60, 30 |

A percentage above zero with a length below it is right, and the insets are
right both ways: it is the sign of the percentage, in `width`, `height`, the
margins and the padding. `margin-left: -50%` beside `left: 50%` is how a box
was centred before `transform`; `calc(100px - 10%)` is how a gutter is taken
off a fixed width.

**Resolved by Phase 892** (`docs/phases/892-a-negative-percentage-is-a-share.md`,
finding 892): the first seven rows of the table now match the standard. The
sentinel is `kNoPercent`, a value no percentage can equal, so a negative share
is kept. Layout clamps a negative width, height, or padding to 0 where it is
used, and refuses a plain negative width or padding at parse.

**Was open:** the first seven rows of the table. A percentage of a padding
below zero is not valid and is not asked; a `calc()` there that comes out
below zero is clamped to 0 where it is used, not dropped.

## Files

- `src/layout/LayoutBox.cpp`: `resolve_percentages`, whose `apply` begins
  `if (percent < 0.0f) return;`.
- `include/litebird/css/StyleResolver.hpp`: the `*_percent` fields of
  `ComputedStyle`, whose "none" is `-1`.
- `src/css/StyleResolver.cpp`: `apply_longhand`, where `deferred_percent`
  starts at `-1.0f`.

## Described in

- `docs/phases/755-the-box-length-calc-percentage-took-the-basis.md`: the
  phase that carried a `calc()`'s percentage through those fields.

## Note

Found by the landing session's trial of #755 on 7 December 2026: 22 of its 24
boxes stood where the standard puts them, and one of the two others was this.
The bare `-5%` is older than #755.
