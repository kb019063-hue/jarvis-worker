# Four rows of "Open tasks" are done: a flex paint order, a `calc()` in an integer slot, a no-grammar integer property, an inline-flex baseline

Found on 1 January 2027, probing the open rows around the flex and `calc()`
work that #1667, #1696, #1791, #1237, #1248, #1259, #1475 and #1546 landed.
Each row below was read whole first, and then asked of the engine on `6fe8e8b`
with `build/litebird --run-script` on pages of my own; nothing here is a
reading of a write-up alone. The strike rule is `AGENTS.md` point 4, enforced
by `struck_only` in `tools/ci/check_pr.py`; #1590, #1619, #1643, #1702, #1705,
#1732, #1743 and #1783 are its earlier uses.

**Done in #1815** (no phase, no finding: a document-only pull request): the
four rows struck in `AGENTS.md` with their phase links, and this file's own row
struck with them.

| row | done in | the probe, and what it answered |
| :--- | :--- | :--- |
| An `inline-flex` box is aligned by its last item's baseline, not its first's | Phase 1546 | `font: 16px/20px serif`, the box then a block after it, `getBoundingClientRect`: an item of 30px first, then a 16px one — box 20 high, next block at **25** (Chromium 25); the same items in the other order — box 20, next at **20** (Chromium 20); one 30px item alone — box 20, next at **25** (Chromium 25). The file has no open section left. |
| A flex container paints its items in document order: `order` moves their place, not their paint | Phase 1696 | a 300px `display:flex` row of two 50px items, both `margin-right:-50px` so they share x = 0..50, read through `--dump-paint`: red `order:1` then blue `order:0` paints `#0000ff` then `#ff0000`, so red is on top (Chromium red); red with no `order` then blue `order:-1` the same, `#0000ff` then `#ff0000` (Chromium red). |
| A `calc()` in an `<integer>` slot is refused where the browser keeps it | Phase 1237 | `z-index: calc(1 + 2)` reads back `calc(3)` and computes **3**; `calc(1.5)` computes 2, `calc(2.5)` 3, `calc(-1.5)` -1 (half up); `calc(9999999999)` computes **2147483647** (clamped); `column-count: calc(1 + 1)` computes 2; `order: calc(2 + 3)` computes **5**. Two items the file left open answer too: `orphans: calc(2 + 1)` reads back `calc(3)` (the grammar 1248 gave it), and `order` reaches the layout since Phase 1667. The one difference the file accepted stays accepted: an integer above 2^31 is written as this engine writes it (`calc(1e+10)`) where Chromium writes `calc(2.14748e+09)`; "nobody is held to the browser's number formatting here". |
| A property with an initial value and no grammar takes any text: `orphans`, `widows` and `tab-size` since Phase 1248, `zoom` since 1259, the calculator's quotient in Phase 1475 | Phases 1248, 1259 and 1475 | `orphans: red`, `0` and `1.5` are no declaration (computed 2), `+3` reads `3`, `calc(-1)` computes 1 (floored); `widows: red` refused, `calc(1.5)` computes 2; `tab-size: -1` refused, `0` reads `0`, `2em` computes `32px`, `calc(2 + 2)` computes 4, `calc(-1px)` computes `0px`, `calc(2 + 2px)` refused; `zoom: red` refused, `150%` computes 1.5, `1.5` computes 1.5, `calc(1 + 1)` computes 2. The file's last open line is "- None." |

The rows beside these that are **not** struck, and why: row 121 (a removed
frame's retained document) and row 120 (a frame's own `getComputedStyle`
before removal) still have their open sections, and row 131's own second item —
the layout never reads `aspect-ratio` — is untouched by any phase, which is why
its first item being done does not strike the row.
