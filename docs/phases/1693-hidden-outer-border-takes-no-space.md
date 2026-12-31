# Hidden outer collapsed borders take no grid space

Phase 1693 measures row 6's remaining outer-edge hidden-border case. Phase 754 established hidden-first precedence at internal shared edges, but explicitly left outer edges and their geometry outside that measurement. A paired probe with a two-pixel hidden row-group top border against six-pixel solid cell and table borders exposed the difference: Chromium suppresses the border and gives the edge no layout space, while the engine retained the hidden candidate's declared width. The engine painted the cell background through rows 30–31 where Chromium painted white — **240 differing pixels** (`120 × 2`) on the hidden table.

## What changed

`src/layout/FloatTableLayout.cpp` now gives a hidden winner zero width for the outer-edge reservation and for the touching cells' outer layout geometry. The hidden paint style is retained, so the competing visible borders remain suppressed. The established internal `border_override` contract is unchanged; visible outer-border rounding is unchanged too.

`tests/render/reftests.json` adds `collapsed_table_hidden_row_group_suppresses_outer_cell_border`, with **14 exact-pixel assertions**. Two otherwise identical tables provide a hidden case and a solid control, so the test checks both suppression and the visible six-pixel control band. `tests/suites/1693-hidden-outer-border-takes-no-space.cpp` holds the same geometry and pixel contract in the engine suite.

## Verification

The exact fixture extracted from `tests/render/reftests.json` was rendered at **800×600** in **Chromium 158.0.0** and in `build/litebird`; the full RGBA captures differ in **0 pixels** after the fix (240 before it).

- `make -j2 suite SUITE=tests/suites/1693-hidden-outer-border-takes-no-space.cpp` — **1 suite passed**.
- The existing Phase 543, 754, 1283 and 1407 suites each pass alone.
- `python3 tools/conformance/render_check.py --binary build/litebird --no-self-test` — **102/102 pages match their reference pixels**.

## Still open

This fixture covers a row-group hidden top edge against wider cell and table candidates. Other hidden-border origins and sides, text-glyph line breaking/bidi, and complete CSS 2.1 §17.6.2.1 coverage remain open; this is not a claim of complete collapsed-border conformance.
