# Finding 709 — the table UA rule omitted the default spacing

**Resolved by** [Phase 709](../phases/709-ua-table-border-spacing.md).

## 1. What was wrong

A separate-border table with no author `border-spacing` declaration used zero
spacing in Litebird, while the HTML rendering default is `2px`. This moved the
cell grid to the table edge and made the seven boxes on `table-ua-spacing`
disagree with the reference.

## 2. What changed

The layout UA rule now sets `border-spacing: 2px`. Row and row-group geometry
starts after the table's outside spacing and spans only the inner cell grid.
Explicit declarations remain authoritative: the `table-cells` page sets
`border-spacing: 0` and continues to agree. A focused suite covers the table,
row group, row, and cell positions and widths.

## 3. How it is verified

`make reference-diff` reports `table-ua-spacing` and `table-cells` agreeing on
all 7 boxes. The full regression and conformance results are recorded in
[Phase 709](../phases/709-ua-table-border-spacing.md).

## 4. What is still open

Nothing remains in this table-spacing defect. The other three layout defects
recorded in the Phase 704 task are separate work.
