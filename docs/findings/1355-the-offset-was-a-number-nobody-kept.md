# Finding 1355 — the offset was a number nobody kept

- **Phase:** [1355 — a scroll offset moves what the box holds](../phases/1355-a-scroll-offset-moves-what-the-box-holds.md)
- **Suite:** `tests/suites/1355-a-scroll-offset-moves-what-the-box-holds.cpp`
- **Roadmap:** Wave 3 row 19, *`overflow: auto` actually scrolls*
- **Date:** 2026-12-22

## What a page saw

```html
<div id=b style="width:100px;height:100px;overflow:hidden">
  <div id=k style="width:100px;height:300px"></div>
</div>
<script>
  b.scrollTop = 50;
  b.scrollTop;                       // Chromium 158: 50. The engine: 0.
  k.getBoundingClientRect().y;       // Chromium 158: -50. The engine: 0.
  b.scrollTop = 5000; b.scrollTop;   // Chromium 158: 200. The engine: 0.
  b.scrollTo({top: 40});             // Chromium 158: 40. The engine: nothing.
  b.scrollBy(0, 10);                 // the same.
</script>
```

The box knew exactly how far it *could* scroll — Phase 1295 had taught it to
measure its scrollable overflow — and answered 0 when asked where it was, kept
nothing when told to go there, and had four methods declared at arity 0, so
`scrollTo(0, 40)` was handed no arguments and returned `undefined` into the void.
Every page that scrolls a panel, a list or a code block did nothing at all, and
every page that reads `scrollTop` to place something read 0 forever.

## Why it survived

Because nothing asked. Phase 1295's suite ended with two checks that *recorded*
`scrollTop === 0` after assigning 1000 — an assertion that the engine does not
scroll, which is exactly the shape of a bug dressed as a boundary. This phase
turned those two checks into the clamp they imply (`50` and `100`, the areas
Phase 1295 had just taught the box to measure) and wrote the offset end to end.

## The two rules a browser applies that are easy to get wrong

1. **The offset is applied where a descendant is measured, not in the layout.**
   `getBoundingClientRect` answers viewport coordinates, so a scrolled ancestor
   subtracts from its descendants' rects; the layout's boxes do not move, and a
   second read of `offsetTop` still answers what the flow said.
2. **A member the caller left out is not a member.** `scrollTo({top: 40})` must
   not move `scrollLeft` — Chromium keeps 120 — and `scrollTo(5)` converts the
   number to `ScrollOptions` with every member absent, so it moves nothing. The
   first cut of this phase read an absent member as 0 and scored `0x40` where
   Chromium scored `120x40`.

## What it does not fix

`scrollIntoView`, `behavior: "smooth"`, painting at an offset, RTL's leftward
origin and a long unbreakable word's contribution to the scrolling area all
remain open, each named in the phase write-up's *Still open*.
