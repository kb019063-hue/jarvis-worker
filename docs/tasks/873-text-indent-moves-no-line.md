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
length, a percentage is of the block's own inline-axis inner size (the
row's own table says so: 40 is 10% of the 400px block, measured in a page
800 wide; CSS Text 3, `text-indent`), a value below zero hangs the line
out (a length and a share alike: `calc(10% + 4px)` lays 44, `-5%` lays
−20), and the property is inherited, through an anonymous block's copy as
well as a child's — and an anonymous block takes it only as its parent's
first child, so a later run after a block child starts at the edge (CSS 2.1
§16.1). `make suite
SUITE=tests/suites/900-text-indent-moves-the-first-line.cpp` → `1 suite(s)
passed`, and the same suite against the one layout line reverted fails at
its first assertion. The landing session's reference run against Chromium
158 (30 measures on one page) mended the share's basis and that
first-child rule into this phase.

**Still open:** what Phase 900 found beside the four rows, none of it
measured: which way the indent hangs in an `rtl` container (the fix adds to
the x this engine accumulates from, which is the LTR content edge — the
reference run saw the same); and intrinsic sizing
(`min_content_width` / `max_content_width`) ignores the indent.

## Files

- `include/litebird/css/StyleResolver.hpp`: the three `ComputedStyle`
  members.
- `src/css/StyleResolver.cpp`: the `apply_longhand` branch, the parent copy,
  `inherited_only`'s copy, `defers_its_percentage`, `hash()`.
- `src/layout/LayoutBox.cpp`: the first line's start and the share's
  resolution in `layout_inline_formatting_context`.
- `tests/suites/900-text-indent-moves-the-first-line.cpp`.

## Described in

- Nowhere before; `docs/phases/900-text-indent-moves-the-first-line.md` now.

## Note

Found by the landing session's trial of #755 on 7 December 2026, in whose
scope it was not. `text-indent: -5%` is a share and not "none": the fields
ride `kNoPercent`, the sentinel Phase 892 brought to the box lengths the
same day — see the finding, where the `-1` scheme this phase first worked
around is recorded.
