# Finding 619: Equal cell and row borders were not measured

The existing pixel suite tested that a wider cell border beats a narrower adjacent cell border. It did not exercise CSS 2.1 §17.6.2.1's border-origin tie-break, where equal-width, equal-style cell and row borders conflict and the cell origin wins.

The new exact-pixel case places a 4px red bottom border on the first row's cell and a 4px green bottom border on the row. The standard requires one collapsed red band; Litebird currently paints the cell's red band and then the row's green border as a second band. This confirms an engine defect, so the reftest records it as a known failure instead of accepting the engine's output as truth.

Verification: `python3 tools/conformance/render_check.py --binary build/litebird --filter collapsed_table_cell_border_precedes_equal_row_border --verbose` reports **0/1 matching, 1 known failure accounted for**. The harness decodes PNG independently and asserts the pixel coordinates and colors directly.

Still open: fixing collapsed-border resolution/painting so the cell border wins without a second row-border band, and measuring remaining style/width/side and rowgroup/column precedence cases.
