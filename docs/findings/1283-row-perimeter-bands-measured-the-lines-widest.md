# Finding 1283 — Row perimeter bands measured the line's widest crossing, not their own segment's

**Severity:** incorrect collapsed-table border appearance at row perimeter corners and segment ends. CSS 2.1 §17.6.2.1 resolves the conflicting borders on a boundary by width, then style, then origin; the bands those winners become must then be placed against the perpendicular bands they meet. The engine placed every band end against the *widest* band anywhere on the crossing line, and painted a vertical perimeter band over a horizontal one of the same origin, so a row's four-sided border disagreed with Chromium wherever two crossing bands of different widths met, and the equal-width corner went to the wrong side.

**Repro:**

```html
<!doctype html>
<style>
  html, body { margin: 0; background: #ffffff; }
  table { border-collapse: collapse; margin: 16px; border: 3px solid #000000; }
  td { width: 40px; height: 24px; padding: 0; border: 2px solid #888888; background: #ffee88; }
  .r0 { border-top: 6px solid #cc2222; border-left: 6px solid #2244aa; }
  .r1 { border-bottom: 6px solid #00aa00; border-right: 6px solid #ffcc00; }
</style>
<table>
  <tr class="r0"><td></td><td></td></tr>
  <tr class="r1"><td></td><td></td></tr>
</table>
```

Chromium 158.0.0 paints 66 pixels differently from the engine on this page:

1. **Top-left corner (`x=16..21, y=16..21`)**: both bands are the row's, both 6px. Chromium lets the *horizontal* top run through the corner and the blue left band starts at `y=22`; the engine's perimeter push order (top, right, bottom, left) painted the vertical last and the blue kept the square.
2. **Top band's right end (`x=109, y=16..21`)**: the right line's band at row 0 is the 3px black side, but 6px yellow sits further down the same line. Chromium ends the red top at `x=108` (the local 3px half); the engine used the line's widest (6px) and painted red through `x=109`.
3. **Interior line right (`y=46..47, x=104..109`)**: Chromium's yellow right band starts at `y=46`, running through the 2px grey interior line, and cuts row 0's black side off at `y=46`; the engine started the yellow at `y=48` and let the grey and the black take those pixels.
4. **Bottom band's left end (`x=16..17, y=72..77`)**: the left line's band at row 1 is the 3px black side; Chromium's green bottom starts at `x=18`, the engine at `x=16` (the line's widest, the 6px blue above).

The same local-measurement rule shows on a second page: an interior column's 6px top segment starts at `x=60` — the 3px interior band's far edge from its own side — and the 3px interior band begins at `y=26`, underneath it; the engine started the top segment at `x=63` and left the interior band uncovered above `y=26`. A third page holds the division: two adjacent 6px top segments meet at `x=61/62`, where the 2px crossing band ends, with no overlap and no gap.

**What changed:** each band's lead and trail now measure the perpendicular band *local to that segment* — a horizontal band ending at v-line `V` on line `L` meets the vertical band of row `min(L, rows-1)`, a vertical band ending at h-line `L` on v-line `V` meets the horizontal band of column `min(V, cols-1)` — instead of the widest band on the line. Both ends reach outward over that half width; the existing strictly-wider clip pass then trims a band back where the crossing is the wider one (the interior band under the blue top), and the equal-width overlap at a corner is settled by a paint-order tie-break: at equal origin the horizontal band paints after the vertical one, and within one orientation the earlier segment of a line paints after the later one, so the left/upper neighbour owns the shared crossing. Width and origin still outrank both, which the Phase 1210 reftests hold.

**Verification:** `make -j2 test` passes **1139/1139** engine suites (including `tests/suites/1283-row-perimeter-bands-measure-their-crossing.cpp`) and **114/114** cross-origin checks. `make render-conformance` matches **86/87** pages with the one recorded RTL inline-order known failure (**87 of 87** accounted); the three reftests this phase added hold the corner, the local ends, and the segment division. All seven Chromium probe pages are pixel-identical to the engine after the change (`p1group`, `p2row`, `p3gap`, `p4gaptable`, `p5vend`, `p6hend` bands, `p7overlap`). See [Phase 1283](../phases/1283-row-perimeter-bands-measure-their-crossing.md).

**Scope:** the measurement covers row and row-group perimeter bands and the segment ends of every resolved line, with the equal-origin corner tie and the strictly-wider clip. A separate pre-existing defect found on the `p6hend` probe — the engine's cell background stops 2–3px short of its cell's right edge where rows carry different border widths — is a cell-background layout issue, not a band issue, and is left open. Side/direction ties beyond the RTL band fill, currentcolor, the diagonal corner split, multi-value border-color parse, and complete §17.6.2.1 coverage remain open as [Finding 1262](1262-one-colour-field-painted-all-four-edges.md) records.
