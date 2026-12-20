# Finding 1210 — Collapsed-table border origins at row, group, and column boundaries were unmeasured

**Severity:** incorrect collapsed-table border appearance. CSS 2.1 §17.6.2.1 resolves conflicting borders on a collapsed-table boundary by width, then style, then origin, and the winning border paints once. The engine measured only some of those conflicts (Phases 498, 644, 737, 784 taught it cell/row, row-group, and table-perimeter cases) and painted the rest with guessed half-widths, so row-group, column, and column-group winners did not reliably reach the pixels, a column's full-height band did not survive a row's crossing band, and the wider border did not run whole through a T-junction.

**Repro:**

```html
<!doctype html>
<style>
  html, body { margin: 0; background: #ffffff; }
  table { border-collapse: collapse; margin: 16px; border: 6px solid #2244aa; }
  td { width: 40px; height: 24px; padding: 0; border: 2px solid #cc2222; background: #ffee88; }
</style>
<table><tr><td></td><td></td></tr><tr><td></td><td></td></tr></table>
```

Chromium paints the six-pixel table side whole where the two-pixel interior row border meets it (blue at `x=16..21` and `x=104..109`, `y=122..123` in the landing session's measurement: 2×2×6 = 24 pixels); the engine painted the interior red through those pixels. On wider-versus-narrower winners at row-group and column boundaries the engine painted two bands or the loser's colour instead of the winner's single band.

**What changed:** the resolver now compares cells, rows, row groups, columns, column groups, and the table on every collapsed-table boundary (width, style, origin; hidden first), carries the winner's width, style, and colour to the painting cells, and suppresses the group edges' duplicate paint. Each resolved segment becomes one `CollapsedBand` filled lead/trail along its long axis with the widest crossing border, direction-aware for RTL, painted after block backgrounds so cell backgrounds cannot cover it. A strictly narrower band is clipped where a wider perpendicular band crosses it, so the wider border runs whole through a junction and equal widths keep their overlap with the origin order deciding the corner. The focused suite measures the contracts; five reftests hold the pixels, including the T-junction.

**Verification:** `make -j2 test` passes **1087/1087** engine suites and **114/114** cross-origin checks. `make render-conformance` matches **82/83** pages with the one recorded RTL inline-order known failure (**83 of 83** accounted), body-origin **41/41**, canvas toDataURL **45,016/45,016**. The T-junction page is pixel-identical to Chromium 158 over the table's box. `python3 tools/ci/check_suites.py`, `check_docs.py --base origin/main`, `make check-numbers`, and `git diff --check` pass. See [Phase 1210](../phases/1210-collapsed-table-border-origins-are-measured.md).

**Scope:** the measurement covers the boundaries the resolver now resolves with all origins and the strictly narrower T-junction clip. Hidden-border geometry beyond the precedence order, side/direction tie-breakers beyond the RTL band fill, per-edge border colours (longhands share one colour field today), and complete CSS collapsed-border conformance are still open; this is not a claim of full §17.6.2.1 coverage.
