# A hidden outer collapsed border kept its declared width

**Finding 1693.** CSS 2.1 §17.6.2.1 gives `hidden` precedence over every competing collapsed border, and a hidden border paints nothing. At an outer table edge, however, the engine also used the hidden candidate's declared width for layout. In the Phase 1693 probe, a `2px hidden` row-group top border won over `6px solid` cell and table borders, but the engine reserved that two-pixel width and painted the cell background into rows 30–31. Chromium 158.0.0 paints those rows white.

The paired solid control makes the expected geometry explicit: the hidden table's background occupies rows 0–29 and row 30 is white; the control's six-pixel red band occupies rows 80–85 and its background starts at row 86. Before the fix the complete 800×600 captures differed by **240 pixels**, exactly `120` columns across the two extra rows.

## What changed

The outer-edge resolver now uses zero geometry width when the winning style is `hidden`, both for the table's outer reservation and for the touching cells' outer layout. It keeps the hidden style for paint suppression. It does not alter the internal `border_override` widths or the precedence of visible borders.

The reftest `collapsed_table_hidden_row_group_suppresses_outer_cell_border` and the focused suite `collapsed_table_hidden_outer_border_takes_no_space` pin the measured pixels and the absence of the two extra rows.

## Verification

- Exact reftest fixture, Chromium 158.0.0 versus `build/litebird` at 800×600: **0 differing pixels** after the fix, **240** before it.
- `make -j2 suite SUITE=tests/suites/1693-hidden-outer-border-takes-no-space.cpp`: **1 suite passed**.
- Existing Phase 543, 754, 1283 and 1407 suites: **each passed alone**.
- `python3 tools/conformance/render_check.py --binary build/litebird --no-self-test`: **102/102 pages**.

## Left open

Other hidden-border origins and sides are not covered by this fixture. Text-glyph line breaking/bidi and complete CSS 2.1 §17.6.2.1 conformance remain open.
