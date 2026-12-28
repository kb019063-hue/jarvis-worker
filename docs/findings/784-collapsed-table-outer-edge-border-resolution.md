# Finding 784 — The collapsed table perimeter painted two border origins separately

**Severity:** incorrect collapsed-table border appearance. CSS 2.1 §17.6.2.1 resolves conflicting table and cell borders at the perimeter by width, style, and then origin; the engine had no perimeter comparison. A four-pixel green table border and a two-pixel red cell border therefore painted as separate bands instead of one winning border.

**Repro:**

```html
<table style="border-collapse: collapse; border: 4px solid green">
  <tr><td style="width: 40px; height: 20px; padding: 0; border: 2px solid red"></td></tr>
</table>
```

Before the change, the top edge had four green pixels from the table followed by a red pixel from the cell's collapsed half-border. The same extra cell band appeared on the other three outer sides. Internal cell/cell, cell/row, and cell/row-group boundaries already had a winner; the table perimeter was not an input to that resolver.

**What changed:** each fully cell-covered outer side is resolved segment by segment with the table as the lower-origin candidate. The winning width, style, and colour reach the perimeter cell. That cell paints the complete winning width centred on the grid line, and the table reserves the corresponding outside half while suppressing its duplicate paint. An uncovered side is left on the prior paint path rather than suppressed where no cell can paint. The focused suite covers a wider table border, an equal-width/style cell-origin tie, a wider cell border, and pixels; the reftest checks one four-pixel green band on all four sides with no second red band.

**Verification:** `make -j2 test` passes **789/789** engine suites and **114/114** cross-origin checks. The focused suite passes **1/1**; its exact-pixel render check passes **1/1**. `make -j2 render-conformance` matches **76/78** pages, with only the recorded AVIF-decoder and RTL-inline-order known failures; the body-origin corpus passes **41/41** and canvas toDataURL passes **45,016/45,016**. See [Phase 784](../phases/784-collapsed-table-outer-edge-borders.md) for the broader verification results.

**Scope:** table-versus-cell origin conflicts are measured on fully cell-covered perimeter sides only. Row/row-group perimeter candidates, columns and column groups, incomplete perimeter coverage, side/direction tie-breakers, hidden-border geometry, and general collapsed-border geometry are still open; this is not a claim of complete CSS collapsed-border conformance.
