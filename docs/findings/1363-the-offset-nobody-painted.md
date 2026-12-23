# Finding 1363 — the offset was a number nobody painted

Row 19 of `ROADMAP.md` said it in six words — "nothing is painted at an offset
and nothing clips to it" — and only half of that was still true. Since finding
156 a box that clips has clipped its contents at its padding box, and since
Phase 1355 a box keeps `scrollLeft`/`scrollTop` and `getBoundingClientRect`
answers them. Between those two the paint was missing entirely: `paint_atom`
pushed the scrollport clip and then painted the contents at their *unscrolled*
positions, so a scrolled box showed exactly the rows the page had scrolled away
from, and the rows it had scrolled to were below the clip, painted nowhere.

```
400px of content in a 200x100 box     ink rows painted
   scrollTop   0                          25..84
   scrollTop  50                          25..84   Chromium: 25..34
   scrollTop 150                          25..84   Chromium: 75..124
```

## What the paint had to become

CSS Overflow 3 §2.2 is one sentence of geometry: a scroll container's contents
are painted translated by `(-scrollLeft, -scrollTop)`, inside the clip that is
its scrollport. The clip is pushed first, so it is mapped through the transform
in force at the box's own position — a scrollport does not scroll with the
things it holds — and the translate is pushed around `emit_contents` only, so
the box's own border and background stay where the box is. Two containers
compose for free, because two translates multiply.

## The half that was a different bug

A `position: fixed` box is placed against the viewport (CSS 2.1 §9.6.1), so no
ancestor's scroll moves it — and the rect walk Phase 1355 wrote counted every
ancestor's offset regardless. The oracle page put a fixed box at `top: 260`
inside a container scrolled by 40, and Chromium answered 260 where the engine
answered 220. Paint needed the *cancellation* (the pen has already been moved by
every clipping ancestor, so a fixed box translates back), and the rect needed
the walk to stop: both now follow one rule, stated in each file's comment, and
the suite pins the two together so they cannot drift again.

## How it was measured

A page of sized `div`s only — a 200x100 box at (20,20), 5px of white border,
60 black rows then 140 white then 200 black — so nothing in the answer turns on
a font. The ink was read off the rendered bitmap row by row, and the same page
was read in Chromium 158.0.8127.0 for its rects. The seven readings of
`tests/computed/1363-scroll-paint.*` are identical between the two, and the
band table is in the phase. The engine's own answers before this phase were the
same six rows at every offset, which is the shape a missing translate makes.

## What is still not

- **`overflow: clip` is not a keyword of the property here.** The `Overflow`
  enum has `visible`, `hidden`, `auto` and `scroll`; `clip` is an invalid
  declaration, the box keeps `visible`, and Chromium's clip — which is real,
  at the padding box, without making a scroll container — is missing. It showed
  up in the first probe of this phase (ink to row 424 where Chromium stops at
  125) and is [its own task](../tasks/1363-overflow-clip-is-not-a-value.md).
- **Nothing paints a scrollbar**, `scrollIntoView` does not exist,
  `behavior: "smooth"` arrives at once, RTL's leftward scroll origin is not
  modelled, and `position: sticky` is still unmoved — all of them row 19's, none
  of them this translate.
- A `background-attachment: local` layer on a scrolled box still positions
  against the box rather than against the scrolled content.

It paid a pixel debt too: `css-backgrounds/scroll-positioned-multiple-background-images.html`
is a page that scrolls a box, and with the translate it agrees with its
reference, so `make reftests` went from 134 known disagreements to 133 and the
ledger lost that line the same day.

Checked with `tests/suites/1363-a-scroll-offset-moves-the-paint.cpp`,
`./build/test_suite` (1203 suites), `make diff-computed` / `diff-style-api` /
`diff-declarations` (0 disagreements each) and `make reference-diff` (36 pages,
0 disagree, Chromium 158).
