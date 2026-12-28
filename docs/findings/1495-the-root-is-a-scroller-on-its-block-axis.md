# Finding 1495 — the root is a scroller on its block axis

- **Phase:** [1495 — the page keeps the root element's bottom padding in its scroll height](../phases/1495-the-page-keeps-the-root-s-bottom-padding-in-its-scroll-height.md)
- **Suite:** `tests/suites/1495-the-page-keeps-the-root-s-bottom-padding-in-its-scroll-height.cpp`
- **Roadmap:** Wave 3 row 19, *`overflow: auto` actually scrolls, `position: sticky` robustness*

## What a page saw

```html
<html style="padding-top:50px;padding-bottom:200px">
<body style="margin:0;height:600px"></body>
<script>
  window.scrollTo(0, 100000);
  // Chromium 158: scrollY 250, scrollHeight 850. The engine: scrollY 50, scrollHeight 650.
</script>
```

The page's last 200px could not be reached, and `scrollHeight` disagreed with the
page's own padding. Only the bottom edge was lost; the top padding was in the
overflow already, which is why the miss looked like a clamp and not a padding.

## Why it survived

Phase 1295 decided the trailing padding by asking whether the box clips, and every
probe of it used a `div` with `overflow` set. The root clips nothing, so the answer
was `no` for it too, and nothing measured the root against its own padding. The
root's inline-end padding is not in the overflow in Chromium either, which is why a
horizontal probe looked right.

## What it fixed, and what it did not

It fixed the root's block-end padding in the page's scroll area and in the window's
clamp. It does not floor the root's scroll height at the viewport, which Chromium
does and this engine does not (named in the phase's *Still open*).
