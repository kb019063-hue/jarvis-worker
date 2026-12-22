# Finding 1295 — `scrollWidth` answered the padding box

- **Phase:** [1295 — a box answers the area it would scroll](../phases/1295-a-box-answers-the-area-it-would-scroll.md)
- **Suite:** `tests/suites/1295-a-box-answers-the-area-it-would-scroll.cpp`
- **Roadmap:** Wave 3 row 19, *`overflow: auto` actually scrolls*
- **Date:** 2026-12-10

## What a page saw

`scrollWidth` and `scrollHeight` answered the element's padding box, on every
element, whatever its content:

```html
<div id=b style="width:100px;height:50px;overflow:hidden">
  <div style="width:200px;height:10px"></div>
</div>
<script>
  // Chromium 158: 200. The engine, and every engine before this phase: 100.
  console.log(document.getElementById('b').scrollWidth);
</script>
```

That is not a cosmetic difference: it is the number a script divides by to find
how far it may scroll, so a page that scrolls a panel by `scrollWidth -
clientWidth` computed zero and never moved. `clientWidth` and `clientHeight`
were already right — the padding box is exactly what CSSOM View says they are —
which is why the bug survived: the four numbers looked like a consistent set
until they were compared with a browser.

## Why it was written that way

`scrollWidth` was implemented with the one measurement the element already held.
An `Element` keeps its own box, its border and padding edges, and — for CSSOM's
resolved `width` and `height` — its padding box; it does not keep the layout
tree, so a walk of the boxes below it was not available where the getter stands.
The comment on `scrollTop`/`scrollLeft` in the same block said the same thing in
fewer words: *"Nothing scrolls: the offsets stay zero whatever is assigned."*
The four were consistent with each other and wrong about the specification.

## What the browser does

Measured on the watch, Chromium 158, the same session, on pages of sized `div`s
so that no font enters the numbers:

| shape | `scrollWidth`x`scrollHeight` |
| :--- | ---: |
| 200x100 child, `overflow:visible` | `200x100` |
| 200x100 child, `overflow:hidden` | `200x100` |
| a 150x70 float | `150x70` |
| an absolutely positioned 40x30 at `left:140;top:60` | `180x90` |
| `padding:5px` around a 200px child, `overflow:hidden` | `210x60` |
| the same, `overflow:visible` | `205x60` |
| `padding:5px` with nothing inside | `110x60` |
| `padding-bottom:5px`, a 100px child, `overflow:hidden` | `100x105` |
| the same, `overflow:visible` | `100x100` |
| child at `margin-left:99.6px`, 10px wide | `110x50` |
| child at `margin-left:99.4px`, 10px wide | `109x50` |
| child at `margin-left:-30px` | `100x50` |
| long unbroken word in a 100px box | `288x50` |

Six rules are in those rows: the box answers its content at any `overflow`
value; the padding box is the floor, and whether the content overflows is
measured against the *content* box; only a box with a scrolling area adds its
trailing padding, so `overflow:visible` answers the content alone; an
out-of-flow box counts only for its containing block, so a static wrapper takes
nothing from the absolutely positioned boxes inside it and a `position: fixed`
box counts nowhere; a form control's inner boxes are its own; only the
bottom-right extent counts, rounded to nearest. The last row is the residue: the
engine's text box is as wide as the line it was set in, not as its glyphs, so
text does not contribute an extent yet.

The `overflow:visible` half of the padding rule was wrong in this finding's
first version: it generalised from probes that all happened to say
`overflow:hidden`. The landing watch measured the pairs against Chromium
`158.0.8127.0` on 21 December 2026 and sent the phase back with `p5`
(`205x60`, not `210x60`) and `pb` (`100x100`, not `100x105`); the code, the
suite and both documents now carry both halves of the pair.

## What it cost to be wrong

Nothing crashed and no suite failed: the values were internally consistent, and
`clientWidth` agreed with them. What it cost is that the roadmap's `overflow:
auto` row could not start — the painter cannot be told where to put the scrolled
content while the numbers that say how far it may go are the box's own size.
That is what this phase gives back, and the scroll offsets themselves come next.
