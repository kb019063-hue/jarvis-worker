# `text-indent` moves no line

`text-indent` is read by `getComputedStyle` and by nothing that lays a line
out. Measured on 7 December 2026 by the landing session, `main` at
`966c74d`, in a block 400px wide whose text starts at x 0:

| the declaration | `getComputedStyle` | the first line starts at | by the standard |
| :--- | :--- | :--- | :--- |
| `text-indent: 44px` | `44px` | 0 | 44 |
| `text-indent: 10%` | `10%` | 0 | 40 |
| `text-indent: calc(10% + 4px)` | `calc(10% + 4px)` | 0 | 44 |
| `text-indent: calc(40px + 4px)` | `44px` | 0 | 44 |

**Done in Phase 900** ([phase](../phases/900-text-indent-moves-the-first-line.md),
[finding](../findings/900-text-indent-was-read-and-never-laid.md)): all four
of the rows the task named — the first line of a block is indented by the
length, a percentage is of the containing block's width, a value below zero
hangs the line out (a length and a share alike: `calc(10% + 4px)` lays 44,
`-5%` lays −20), and the property is inherited, through an anonymous block's
copy as well as a child's. `make suite
SUITE=tests/suites/900-text-indent-moves-the-first-line.cpp` → `1 suite(s)
passed`, and the same suite against the one layout line reverted fails at
its first assertion.

**Still open:** what Phase 900 found beside the four rows, none of it
measured: which way the indent hangs in an `rtl` container (the fix adds to
the x this engine accumulates from, which is the LTR content edge);
intrinsic sizing (`min_content_width` / `max_content_width`) ignores the
indent; and whether an inline-block's or table cell's own first line should
carry the inherited indent was applied as the block-container rule reads it,
without a Chrome or Firefox run beside it.

## Files

- `include/litebird/css/StyleResolver.hpp`: the four `ComputedStyle`
  members, `CalcParts::text_indent`, `has_percent_lengths()`.
- `src/css/StyleResolver.cpp`: the `apply_longhand` branch, the parent copy,
  `inherited_only`'s copy, `defers_its_percentage`, `hash()`.
- `src/layout/LayoutBox.cpp`: `resolve_percentages` and the first line's
  start in `layout_inline_formatting_context`.
- `tests/suites/900-text-indent-moves-the-first-line.cpp`.

## Described in

- Nowhere before; `docs/phases/900-text-indent-moves-the-first-line.md` now.

## Note

Found by the landing session's trial of #755 on 7 December 2026, in whose
scope it was not. The share keeps its own flag rather than the `-1` sentinel of
the box lengths, because `text-indent: -5%` is a share and not "none" — see
the finding; row 6's negative-percentage question is still open for the
properties that use that sentinel.
