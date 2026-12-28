# Finding 754 — A hidden border lost before collapsed-edge resolution

**Severity:** wrong border appearance. At a shared table edge, CSS 2.1 §17.6.2.1 says a `hidden` border suppresses all competing borders regardless of width. A two-pixel hidden row border instead lost to a six-pixel solid cell border, which painted red.

**Repro:**

```html
<table style="border-collapse: collapse">
  <tr style="border-bottom: 2px hidden green">
    <td style="border-bottom: 6px solid red">first row</td>
  </tr>
  <tr><td>second row</td></tr>
</table>
```

There were two causes. The border shorthand parser skipped emitting `hidden` as a style longhand. Because this shorthand specified a width, its no-width fallback did not run, and the row's computed style was `none`. Separately, the collapsed-edge comparator ranked width before style, so a wider visible candidate could beat a hidden candidate even if the hidden style had reached it.

**What changed:** the shorthand expansion now preserves `none` and `hidden` styles, and the collapsed-border comparator gives hidden candidates precedence before comparing width, style, or origin. The winning hidden style is propagated to each cell that paints a half of the shared edge. The focused engine suite checks horizontal row/cell and vertical cell/cell conflicts; the exact-pixel reftest checks that the six-pixel red band is suppressed entirely.

**Verification:** `make -j2 test` passes **767/767** engine suites and **114/114** cross-origin checks. `make -j2 render-conformance` passes **75/77** render pages, with only the existing AVIF decoder and RTL inline-order known failures; body-origin pages pass **41/41**, and canvas toDataURL checks pass **45,016/45,016**. The focused engine suite and exact-pixel reftest each pass **1/1** independently; the focused suite also passes under ASan/UBSan. See [Phase 754](../phases/754-hidden-collapsed-border-suppression.md).

**Scope:** this corrects hidden precedence among the cell, row, and row-group candidates considered on internal shared edges. Table/column origins, outer edges, and side/direction tie-breakers remain unimplemented and unmeasured.
