# Phase 1283 — Row and row-group perimeter candidates measure their own crossing

**Finding:** [Finding 1283](../findings/1283-row-perimeter-bands-measured-the-lines-widest.md)

Row and row-group border candidates already reached all four perimeter sides in Phase 1210's resolver, and uncovered segments already fell back to the table's band, but the band rectangles those winners became were placed against the wrong crossings: every lead and trail used the widest band anywhere on the crossing line, and at a corner where a row's horizontal and vertical bands met at equal width and origin the perimeter push order let the vertical paint last. A row with a 6px top, left, bottom, and right disagreed with Chromium in 66 pixels — the corner went to the blue left instead of the red top, the top band ran a pixel too far right, the yellow right started two pixels too low, and the green bottom started two pixels too far left.

## What changed

- Each band end now measures the perpendicular band *local to its own segment*: a horizontal band ending at v-line `V` on line `L` meets the vertical band of row `min(L, rows-1)`; a vertical band ending at h-line `L` on v-line `V` meets the horizontal band of column `min(V, cols-1)`. The lead and trail reach outward over that half width — the crossing band's far edge from the band's own side — so a segment divides where its neighbour's crossing ends, not where the line's widest band happens to sit.
- Where the crossing is the strictly wider band, the existing clip pass trims the band back to the crossing's near edge (the 3px interior band under the 6px blue top begins at `y=26`); where the band is the wider one it runs through (the blue top segment starts at `x=60`). Width still outranks everything, which the Phase 1210 T-junction reftest holds.
- The equal-width overlap at a corner is settled by paint order: at equal origin the horizontal band paints after the vertical one — the row's top runs through the corner the row's left would otherwise keep — and within one orientation the earlier segment of a line paints after the later one, so the left/upper neighbour owns the shared crossing (the two 6px top segments divide at `x=61/62` over the 2px line). Origin still outranks both, which Phase 1210's cell-over-row and row-over-column corner reftests hold.
- `tests/suites/1283-row-perimeter-bands-measure-their-crossing.cpp` measures the three pages' pixels against Chromium 158.0.0's answers: the row's four sides (corner, local ends, through-runs), the interior column's top segment, and the adjacent-segment division. Three reftests in `tests/render/reftests.json` hold the same pixels for the render-conformance run.

## Verification

- `make -j2 all`: builds `build/litebird`.
- `make -j2 test`: **1139/1139** engine suites pass and the cross-origin Window/Location and MessageChannel suite passes **114/114**.
- `python3 tools/conformance/render_check.py`: **86/87** render reftests match their reference pixels and the one remaining failure is the recorded RTL inline-order known failure (**87 of 87** accounted for).
- Seven Chromium 158.0.0 probe pages (`p1group`, `p2row`, `p3gap`, `p4gaptable`, `p5vend`, `p6hend` bands, `p7overlap`) are pixel-identical to the engine after the change; `p2row` went from 66 differing pixels to 0 and `p5vend` from 54 to 0.
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base origin/main`, `make check-numbers`, and `git diff --check` pass.

## Scope

This measures row and row-group perimeter band placement and the segment ends of every resolved line, with the equal-origin corner tie and the strictly-wider clip that Phase 1210 established. The `p6hend` probe also exposed a pre-existing cell-background defect — the engine's cell background stops 2–3px short of its cell's right edge where rows carry different border widths — which is a layout issue rather than a band issue and stays open with the finding. currentcolor, the diagonal corner split, multi-value border-color parse (Finding 1262), side/direction ties beyond the RTL band fill, text-glyph line breaking/bidi, and complete CSS 2.1 §17.6.2.1 coverage remain open.
