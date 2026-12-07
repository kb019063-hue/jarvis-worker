# `text-indent` moves no line

`text-indent` is read by `getComputedStyle` and by nothing that lays a line
out. Measured on 7 December 2026 by the landing session, `main` at `966c74d`,
in a block 400px wide whose text starts at x 0:

| the declaration | `getComputedStyle` | the first line starts at | by the standard |
| :--- | :--- | :--- | :--- |
| `text-indent: 44px` | `44px` | 0 | 44 |
| `text-indent: 10%` | `10%` | 0 | 40 |
| `text-indent: calc(10% + 4px)` | `calc(10% + 4px)` | 0 | 44 |
| `text-indent: calc(40px + 4px)` | `44px` | 0 | 44 |

**Still open:** all four: the first line of a block is indented by the
length, a percentage is of the containing block's width, a value below zero
hangs the line out, and the property is inherited.

## Files

- `src/layout/LayoutBox.cpp`: the inline formatting context, where the first
  line's start is set.
- `src/css/StyleResolver.cpp`: the cascade layout reads.

## Described in

- Nowhere yet.

## Note

Found by the landing session's trial of #755 on 7 December 2026, in whose
scope it was not.
