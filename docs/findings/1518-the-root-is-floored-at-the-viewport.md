# Finding 1518 — the root is floored at the viewport

- **Phase:** [1518 — the page's scroll area is never smaller than the viewport](../phases/1518-the-page-s-scroll-area-is-never-smaller-than-the-viewport.md)
- **Suite:** `tests/suites/1518-the-page-s-scroll-area-is-never-smaller-than-the-viewport.cpp`
- **Roadmap:** Wave 3 row 19, *`overflow: auto` actually scrolls, `position: sticky` robustness*

## What a page saw

```html
<body style="margin:0;height:100px"></body>
<script>
  document.documentElement.scrollHeight;  // Chromium 158: 600, the viewport. The engine: 100.
</script>
```

A page whose content is shorter than the window reads its own height as its
scroll height. The width had the same gap: an `html` narrower than the window
answered its own width.

## Why it survived

The root's padding box is the viewport only when the root fills the viewport, which
every page that set no width did. Phase 1408 measured the window's clamp on a page
taller than the viewport, where the floor never shows, and Phase 1495 measured
overflowing pages. Nothing measured a short page's root.

## What it fixed, and what it did not

It floors the root's area at the viewport on both axes. It does not count an
absolutely positioned box beyond the root's padding box, which Chromium does and
this engine does not (named in the phase's *Still open*).
