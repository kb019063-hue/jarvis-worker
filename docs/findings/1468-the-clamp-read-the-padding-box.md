# Finding 1468 — the clamp read the padding box

- **Phase:** [1468 — a sticky box is clamped to its containing block's content box](../phases/1468-a-sticky-box-is-clamped-to-its-content-box.md)
- **Suite:** `tests/suites/1468-a-sticky-box-is-clamped-to-its-content-box.cpp`
- **Roadmap:** Wave 3 row 19, *`overflow: auto` actually scrolls, `position: sticky` robustness*

## What a page saw

```html
<div style="height:100px;overflow:auto;position:relative">
  <div style="position:relative;height:400px;padding-top:120px;box-sizing:border-box">
    <div id=h style="position:sticky;bottom:0;height:40px"></div>
  </div>
</div>
<script>
  // Chromium 158: 120 at scrollTop 0. The engine: 60.
</script>
```

The box sits at the top of the parent's content box. Its `bottom: 0` then asks it
to rise until its bottom meets the scroller's edge, and the clamp is meant to stop
it at the content box's top. It stopped at the padding box's top instead, 120px
higher, so the box rose into the padding.

## Why it survived

Every probe used either no padding or a border, and a border already gave the
right answer, since a border moves the padding box with it. The phase that wrote
the clamp (1367) named the containing block without naming which of its boxes it
meant, and the same word in the spec's text is the content box.

## What it fixed, and what it did not

It fixed the clamp in both branches. It does not fix the page's scroll range,
which ignores a root's padding-bottom and is named in the phase's *Still open*.
