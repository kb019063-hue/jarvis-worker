# Finding 1408 — the page could not scroll itself

- **Phase:** [1408 — a sticky box sticks to the page's own scrollport](../phases/1408-a-sticky-box-sticks-to-the-pages-own-scrollport.md)
- **Suite:** `tests/suites/1408-a-sticky-box-sticks-to-the-pages-own-scrollport.cpp`
- **Roadmap:** Wave 3 row 19, *`overflow: auto` actually scrolls, `position: sticky` robustness*
- **Date:** 2026-12-23

## What a page saw

```html
<div id=h style="position:sticky;top:10px;height:20px"></div>
<div style="height:2000px"></div>
<script>
  window.scrollTo(0, 500);        // Chromium 158: scrollY 500. The engine: 0.
  h.getBoundingClientRect().y;    // Chromium 158: 10.       The engine: 0.
</script>
```

Two different stubs met here. `window.scroll`, `scrollTo` and `scrollBy` were
declared at arity 0 in a list of window methods nobody is there to answer
(`alert`, `print`, `close`), so a page's call was handed no arguments and did
nothing; and a `position: sticky` box with no clipping ancestor got no shift,
because the shift searched for a scrollport and the viewport was not one.

The result is the shape almost every real page is built on — a header that stays
— working nowhere, and a page that cannot even scroll itself to find out.

## Why it survived

The two halves hid each other. Phase 1355 gave *elements* offsets and Phase 1367
gave *sticky boxes* a scrollport, and each phase's oracle used a clipping
ancestor, so the page-level case was never in front of an eye. The window's
stubs sat in a list that reads as "dialogs nobody answers", which is where a
method that *does* something goes to be forgotten.

## What it fixed, and what it did not

Both halves now follow the rules the element path already had — absent dictionary
members absent, one number moving nothing, the root's area minus the viewport as
the clamp, the containing block ending a sticky box's travel — and nine lines
agree with Chromium 158.

It does not fire the document's `scroll` event, paint anything at any offset, or
implement `scrollIntoView`; each is named in the phase's *Still open*.
