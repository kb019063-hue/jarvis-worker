# Phase 1363: a scroll offset moves the paint

`ROADMAP.md` Tier 2 row 19 — *Scrolling & positioning corners, `overflow: auto`
actually scrolls, `position: sticky` robustness* — its Open list's
"**nothing is painted at an offset and nothing clips to it**",
[finding 1363](../findings/1363-the-offset-nobody-painted.md).

## What was wrong

Phase 1355 gave a box a scroll offset that `getBoundingClientRect` answers, and
Phase 1295's clip has held a box's contents at its padding box since finding
156. The *paint* did not read the offset at all: `paint_atom` clipped a box's
contents and then painted them where they would have stood unscrolled. A page
that scrolled a box therefore showed the rows it had scrolled **away** from,
and the rows it had scrolled **to** stayed below the clip, unpainted. On the
page this phase measured — 400px of content in a 200x100 box — every offset
from 0 to 150 painted the same six rows:

```
scrollTop   0   ink rows 25..84      (the first 60-row block, at the padding box)
scrollTop  50   ink rows 25..84      where Chromium has 25..34
scrollTop 150   ink rows 25..84      where Chromium has 75..124
```

## The measurements

A page of sized `div`s only, so nothing turns on a font's metrics: a 200x100 box
at (20,20) with 5px of white border, holding 60 black rows, 140 white and 200
black. The ink was read off the rendered bitmap row by row, and the same page
was read in Chromium 158.0.8127.0 for its rects
(`tests/computed/1363-scroll-paint.*`, seven readings, identical line for line).

| page | what it asks | ink rows | with this |
| :--- | :--- | :--- | :--- |
| `overflow: auto`, offset 0 | where the content starts | 25..84 | 25..84 |
| `overflow: auto`, offset 50 | 10 of the 60 rows left | 25..34 | 25..34 |
| `overflow: auto`, offset 150 | the second block, at 25+200-150 | 75..124 | 75..124 |
| `overflow: hidden`, offset 40 | the same, hidden | 25..44 | 25..44 |
| `overflow: visible` | no clip, no scroll container | 25..84, 225..299 | the same |
| `overflow: auto`, `scrollLeft: 25` | x 25..49 | x 25..49 | the same |
| `padding: 10px`, offset 30 | clip at the padding box, content 10 in | 25..64, x 35..84 | the same |
| two containers, 30 outside and 20 inside | the offsets compose | 25..34 | 25..34 |
| `position: fixed` child, offset 40 | the fixed box does not travel | 60..79, x 150..169 | the same |

The last row turned up a second fault, in the half Phase 1355 wrote: the rect
walk counted *every* ancestor's offset, including for a `position: fixed` box,
whose containing block is the viewport (CSS 2.1 §9.6.1). On the oracle page the
fixed box stands at `top: 260` and Chromium says 260; the engine said **220**,
which is 260 minus the container's 40. Paint would have disagreed with the rect
had only one half been mended.

## What changed

1. **`src/render/PaintCommand.cpp`** — `painted_scroll_offset` and
   `inherited_scroll_offset`, and in `paint_atom`: the box's chrome, then the
   scrollport clip, then a translate of `(-scrollLeft, -scrollTop)` around its
   contents, so what a box holds is painted at its offset inside the clip. The
   clip is pushed *before* the translate and so is mapped through the transform
   in force at the box's own position — a scrollport does not scroll with what
   it holds. A `position: fixed` box cancels its ancestors' total first, since
   the pen has already been moved by them.
2. **`src/js/DomElementBindings.cpp`** — `ancestor_scroll_offset` starts outside
   every scroll for a fixed element and stops at a fixed ancestor, so a fixed
   box's rect and its ink agree.

## What is left

- **`overflow: clip` is not a value of the property here**: `Overflow` has
  `Visible`, `Hidden`, `Auto` and `Scroll` and no `Clip`, so `overflow: clip` is
  an invalid declaration, the box keeps `visible`, and its content is painted
  past the box (ink to row 424 in a page Chromium clips at 125). Found while
  measuring this phase, and its own task:
  [`docs/tasks/1363-overflow-clip-is-not-a-value.md`](../tasks/1363-overflow-clip-is-not-a-value.md).
- Still open on row 19: `scrollIntoView`, `behavior: "smooth"`, RTL's leftward
  origin, scrollbars (nothing paints one), and `position: sticky`, which is
  unmoved.
- A scrolled box's *background* `attachment: local` still positions against its
  own box rather than the scrolled content.

## Checks

- `make -j2 build/test_suite` and `./build/test_suite` — green, **1203** suites,
  the new one included (`tests/suites/1363-a-scroll-offset-moves-the-paint.cpp`,
  one `TEST(a_scroll_offset_moves_the_paint)`: the band table above, the two
  scroll containers, and the fixed box's ink and its rect).
- The oracle page against Chromium 158.0.8127.0 — seven readings, **identical**.
- `make diff-computed` / `diff-style-api` / `diff-declarations` — 0
  disagreements; `make reference-diff` — the 36-page layout corpus against
  Chromium, 0 disagree.
- `make reftests` — 502 pairs, 369 agree, **133 disagree, exactly the ledger's**.
  One debt is paid rather than added: `css-backgrounds/scroll-positioned-multiple-background-images.html`
  is a page whose content is scrolled, and with the translate it now agrees, so
  the ledger goes 134 → 133.
