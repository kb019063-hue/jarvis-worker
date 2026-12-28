# Phase 1210 — Measure collapsed-table border origins with reftests and a suite

**Finding:** [Finding 1210](../findings/1210-collapsed-table-border-origins-are-unmeasured.md)

A collapsed table's border bands at row, row-group, column, and column-group boundaries were painted without a measured winner: the resolver compared candidates only where a previous phase had taught it to, and the bands themselves were emitted as ad-hoc border commands with half-widths guessed per line. A four-pixel row-group border and a two-pixel cell border met at a shared edge and painted as separate bands or as the wrong colour; a column's full-height band did not survive a row's crossing band; and the wider of two crossing borders did not run whole through a T-junction — Chromium keeps the six-pixel table side continuous where a two-pixel interior row border meets it, and the engine let the narrower line take 24 pixels out of it.

## What changed

- The resolver now considers every origin on every collapsed-table boundary: cells, rows, row groups, columns, column groups, and the table, ordered by width, then style, then origin, with hidden borders taking precedence before width. The winning width, style, and colour reach the cells that paint each segment, and the row-group, column, and column-group edges suppress their duplicate paint after resolution.
- Each resolved boundary segment becomes one `CollapsedBand` (rect, colour, style, width, orientation) in `LayoutBox`, filled lead/trail along the band's long axis using the widest border on the crossing line, direction-aware for RTL. The bands are painted after block backgrounds and column layers, so cell backgrounds can no longer cover them.
- A strictly narrower band is clipped where a wider perpendicular band crosses it, so the wider border runs whole through a junction: the two-pixel interior row border stops at the six-pixel table side, and the 24 pixels Chromium paints blue there are painted blue. Equal widths keep their overlap and the origin order decides the corner, which the corner reftests hold.
- `tests/suites/1210-collapsed-table-border-origins-are-measured.cpp` measures the resolver's contracts: per-side winner propagation to cells, the table's outside-half reserve, the suppressed duplicate row-group edge, column/colgroup participation on vertical lines, the origin sort, and the band geometry (lead/trail, direction). Five reftests hold the pixels: the cell-corner band, the adjacent top bands, the uncovered perimeter segment, the row-top band over the column corner, and the T-junction clip.

## Verification

- `make -j2 all`: builds `build/litebird`.
- `make -j2 test`: **1087/1087** engine suites pass and the cross-origin Window/Location and MessageChannel suite passes **114/114**.
- `make render-conformance`: **82/83** render reftests match their reference pixels and the one remaining failure is the recorded RTL inline-order known failure (**83 of 83** accounted for); body-origin pages pass **41/41** and canvas toDataURL checks pass **45,016/45,016**.
- The five Phase 1210 reftests pass with exact pixels, and the T-junction page is pixel-identical to Chromium 158 (`tools/watch/chrome.sh`, zero differing pixels over the table's box).
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base origin/main`, `make check-numbers`, and `git diff --check` pass. CI run `50483893178` on the phase's head before the landing session's T-junction mend succeeded (11 SUCCESS, 11 SKIPPED).

## Scope

This measures collapsed-table border origins where the resolver now carries a winner to a painting cell: cell/row/row-group on horizontal lines, cell/column/column-group on vertical lines, and the four fully covered perimeter sides, with the T-junction clip for strictly narrower crossings. Hidden-border geometry beyond the precedence order already in the resolver, side/direction tie-breakers beyond the RTL direction-aware band fill, per-edge border colours (a declaration's longhands still share one colour field), and complete CSS 2.1 §17.6.2.1 collapsed-border conformance remain open.
