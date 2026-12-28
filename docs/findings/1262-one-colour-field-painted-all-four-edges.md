# Finding 1262 — One colour field painted all four border edges

**Severity:** incorrect border appearance. CSS 2.1 §8.3 gives each border edge its own `border-*-color` value, and a box may declare four different colours. The engine kept `border-width` and `border-style` per edge but stored a single `border-color`, so the last colour declaration the cascade applied painted the whole ring, and the collapsed-border resolver read that same field for every side of every candidate.

**Repro:**

```html
<!doctype html>
<style>
  html, body { margin: 0; background: #ffffff; }
  #a { position: absolute; left: 20px; top: 20px; width: 80px; height: 60px;
       border-top: 6px solid #cc2222; border-left: 6px solid #2244aa;
       border-bottom: 6px solid #00aa00; border-right: 6px solid #ffcc00;
       background: #ffee88; }
</style>
<div id="a"></div>
```

Chromium 158 paints four colours, one per edge; the engine painted the whole ring `#ffcc00`, the declaration applied last — 2,868 differing pixels on the two-box probe page. A collapsed table whose cells declare `border-left/right: 2px solid #2244aa` and `border-top/bottom: 6px solid #cc2222` painted its vertical bands red (288 differing pixels): the resolver asked one field for a vertical line's colour and got the horizontal one. `getComputedStyle` answered `border-top-color` and `border-left-color` correctly all along — the declarations were per-edge; only the used value was not.

**What changed:** `ComputedStyle::border_color` is `EdgeColors`, one value per edge parallel to `border_width` and `border_style`; the `border` shorthand colours all four, a longhand writes its own edge, and hashing, transitions and the inline-style copy follow. The collapsed-border resolver reads each candidate's own side (direction-aware on vertical lines, per `side` on the perimeter), and `DrawBorderCommand` carries the four colours through `edge_colors` for a non-uniform ring, with the single `color` holding the top edge for readers that want one. The focused suite holds parsing, the command and the resolver's bands; the reftest holds both boxes' pixels.

**Verification:** `make -j2 test` passes **1122/1122** engine suites and **114/114** cross-origin checks. `make render-conformance` matches **83/84** pages with the recorded RTL inline-order known failure (**84 of 84** accounted), body-origin **41/41**, canvas toDataURL **45,016/45,016**. The six-page computed probe (`tools/computed/1262-per-edge-border-colours.py`) agrees with Chromium 158 **6 of 6**. Pixel probes against Chromium 158: the four-colour page **2,868 → 126** differing pixels (the rest are the corner squares), the collapsed table **288 → 0**. See [Phase 1262](../phases/1262-per-edge-border-colours-are-kept-apart.md).

**Scope:** colours a declaration gave each edge are measured through parsing, painting and the collapsed resolver. An edge no declaration coloured still paints the struct's initial black where Chromium paints `currentcolor` (2,325 differing pixels on the `border: 6px solid; color: #ff00ff` probe — resolving it needs the cascade's final `color`), and the bitmap rasterizer splits a corner square where two colours meet squarely where Chromium draws the diagonal (126 pixels over four corners). Those two and complete CSS 2.1 §8.3 border conformance remain open.
