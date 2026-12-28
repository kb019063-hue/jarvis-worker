# Side/direction ties in the collapsed borders are the edge grid's order

Phase 1407 closes row 1's open clause **side/direction ties in the collapsed borders beyond the RTL band fill** (this file's number is the pull request's). Where two collapsed bands of equal width, style and box meet, Chromium's `TableCollapsedEdge` finds a tie and the edge grid's own paint order decides the square: for each table row line the vertical edges in column order interleaved with that line's horizontal segments, so a vertical band paints after the segment to its left and before the one to its right. Which physical corner is "leading" follows the grid's source order, so `direction:rtl` swaps the corners — the direction half of the clause. The engine painted the horizontal band over the vertical one at every interior crossing and at the trailing corner (its tie sort put every vertical band before every horizontal band of the line, and its joint extensions always reached), while Chromium keeps the vertical band running through interior crossings and owning the trailing corner.

## What was pinned

All against Chromium 158.0.0 (`build/reference`), 800x600, measured 24 December 2026 with the probe pages kept in `/tmp/probe1407` (`cmp.py` decoding both PNGs):

- **T1–T6** (two cells side by side, red/blue tops, black sides, `direction:rtl` variants): **192 → 0** differing pixels. Every interior crossing square is the vertical band (black), in LTR and RTL alike; the leading corner square is the horizontal band, the trailing corner is the vertical band — T3's left corner red in both engines, T1's right corner black in Chromium where the engine painted blue.
- **P1–P5** (row tops meeting cell sides, with box-order and same-box ties): **96 → 0** differing pixels. P1: the cell's left band, whose box precedes the row's, keeps the corner square (both engines). P2: the row's top, whose box precedes the cell's, beats the cell's left at the interior crossing (Chromium blue square, engine red before the fix). P3: the vertical band runs through the row's top line at the interior crossing while the row's top stops at its edges. P4/P5: same-box ties at the trailing corner go to the vertical band.
- The four reftests the earlier phases hold (cell-corner band, row-top over column corner, adjacent top bands, T-junction clip) were re-derived from the same win conditions before the change and still pass: a strictly narrower band retracts through the clip pass, a descendant's band still keeps its corner over its ancestor's, and the row's top still covers a column's corner because columns paint before rows.

## The fix

`src/layout/FloatTableLayout.cpp`, four pieces:

1. **`ResolvedBand.box_index`** — the winning source box's tree index within its origin (cells: placed index, rows: row index, sections: group index, columns/column-groups: span index, table: 0), carried from every `consider_*` winner so ties can be ordered by source position rather than by which band the resolver happened to emit first.
2. **The tie sort is the edge grid.** The `stable_sort` that put every vertical band before every horizontal band of a line now orders each band by its grid coordinates: a vertical edge at `(segment, 2·line)`, a horizontal segment at `(line, 2·segment+1)` — the interleave Chromium walks in `PaintCollapsedBorders`. At a tie the later grid position paints last and is seen: the vertical band at an interior crossing, the horizontal at the leading corner, the vertical at the trailing corner.
3. **Per-end joints** replace the always-reach geometry. `h_at`/`v_at` maps find each band's flanks; `style_rank` and `compare` mirror `CompareForPaint` (width, then style, then origin, then box index; a band that does not paint — none, hidden, zero width — never takes a joint); a `joint()` per band end applies Chromium's verbatim win conditions — inline start `inline_vs_block != -1 && inline_compare != 1`, inline end `!= -1 && inline_compare != -1`, block start `inline_vs_block != 1 && block_compare != 1`, block end `!= 1 && block_compare != -1` — and the keeper reaches over the square by half the winning crossing band's width while the loser stops at the square's edge. The cross-width is the block winner's for a horizontal edge and the inline winner's for a vertical one, measured at that end of that segment, not the widest band anywhere on the line.
4. **The clip pass stays** for bands whose bodies overlap without a joint between them (the 1210 T-junction); with the joints correct it finds nothing on the ties.

## What holds it

- `tests/suites/1407-side-and-direction-ties-in-the-collapsed-borders.cpp` — the LTR corner ties (leading red, trailing black), the `direction:rtl` mirror (leading black at the physical right, trailing red at the physical left), and the interior crossing won by box order, every expected pixel Chromium's.
- The reftests `collapsed_table_corner_ties_follow_the_edge_grid_order` and `collapsed_table_vertical_band_runs_through_the_row_top_at_the_crossing` in `tests/render/reftests.json`, their assertions measured in Chromium before they were written.

## Gates

`make -j2 test` passes **1,224/1,224** engine suites and **114/114** cross-origin checks; `make render-conformance` matches **93/93** reftests (the two new ones included) and **41/41** body-origin pages, canvas toDataURL **45,016/45,016**; `make reference-diff` matches **36/36**; `tools/ci/check_suites.py`, `tools/ci/check_docs.py`, `make check-numbers` and `git diff --check` are clean; both probe pages are pixel-identical to Chromium (**0** differing pixels each, from 192 and from 96).

Still open at task level after this phase: text-glyph line breaking/bidi, and complete CSS 2.1 §17.6.2.1 coverage.
