# Finding 1367 — sticky was a word the cascade dropped

- **Phase:** [1367 — a sticky box sticks to its scrollport](../phases/1367-a-sticky-box-sticks-to-its-scrollport.md)
- **Suite:** `tests/suites/1367-a-sticky-box-sticks-to-its-scrollport.cpp`
- **Roadmap:** Wave 3 row 19, *`overflow: auto` actually scrolls, `position: sticky` robustness*
- **Date:** 2026-12-22

## What a page saw

```html
<div style="width:100px;height:100px;overflow:hidden">
  <div id=h style="position:sticky;top:10px;height:20px"></div>
  <div style="height:300px"></div>
</div>
<script>
  getComputedStyle(h).position;   // Chromium 158: "sticky". The engine: "sticky".
  h.getBoundingClientRect().y;    // Chromium 158: 10.           The engine: 0.
  scroller.scrollTop = 50;
  h.getBoundingClientRect().y;    // Chromium 158: 10.           The engine: -50.
  scroller.scrollTop = 280;
  h.getBoundingClientRect().y;    // Chromium 158: 0 (released). The engine: -280.
</script>
```

The keyword validated, the computed value echoed it back, and the box did
nothing: it scrolled out of its container like any `static` box, so every page
that pins a table header, a section title or a toolbar scrolled it away.

## Why the computed value told the truth and nothing else did

`position` is answered by echoing the declaration, which is a *specified* value,
while the cascade's `Position` enum had no `Sticky` member and its `if`-chain
stopped at `fixed`. So the page was told `sticky` by a value the layout never
saw — the shape of bug where the answer and the behaviour are produced by two
different pieces of code, and only one of them was asked.

## The two rules the probe settled

1. **The containing block, when it is the scrollport itself, is the port's
   scrollable content.** Otherwise a `top: 200px` box in a 100px port would be
   clamped to nothing, where Chromium answers `400` — the box travels its port.
2. **An inline-level sticky box is clamped by its line, not by its block.** A
   sticky `inline-block` in a `nowrap` line stays at `x: 15` at every
   `scrollLeft`, because the line is 400px wide and the block's content box is
   100.

Both are in the phase write-up, and both were wrong in the first cut of it.

## What it does not fix

Painting at the shift, the viewport as a scrollport, `top` and `bottom` named
together, and a sticky box under a transformed or zoomed ancestor — each named in
the phase's *Still open*.
