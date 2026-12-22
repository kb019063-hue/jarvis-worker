# Phase 1295: A box answers the area it would scroll

Roadmap Wave 3 row 19 (*`overflow: auto` actually scrolls*), the measuring half
of it, [finding 1295](../findings/1295-scrollwidth-answered-the-padding-box.md).

## What was wrong

`scrollWidth` and `scrollHeight` answered the element's padding box:

```cpp
E.getter("scrollWidth", [](Realm& r, Element& el) { return num(el.padding_box().width); });
```

so every box in the engine reported the size it *shows*, never the size it would
scroll, and nothing in the cascade could tell the two apart. CSSOM View §7.2
makes both the box's *scrolling area*, which CSS Overflow 3 §2.2 defines as the
box's **scrollable overflow**: the union of its padding box with the boxes its
contents reach. On a page of sized `div`s — no text, so no font's metrics enter
— Chromium 158 and `main` (`b449249`) disagree on almost every box:

| page | Chromium 158 | `main` | this head |
| :--- | ---: | ---: | ---: |
| `width:100px;height:50px` holding a 200x100 child, `overflow:visible` | `200x100` | `100x50` | **`200x100`** |
| the same with `overflow:hidden` | `200x100` | `100x50` | **`200x100`** |
| a 150x70 float | `150x70` | `100x50` | **`150x70`** |
| an absolutely positioned box at `left:140;top:60` of 40x30 | `180x90` | `100x50` | **`180x90`** |
| `padding:5px` around a 200px child, `overflow:hidden` | `210x60` | `110x60` | **`210x60`** |
| the same with `overflow:visible` | `205x60` | `110x60` | **`205x60`** |
| `padding:5px` with nothing in it, either `overflow` | `110x60` | `110x60` | `110x60` |
| `padding-bottom:5px`, a 100px child, `overflow:hidden` | `100x105` | `100x55` | **`100x105`** |
| the same with `overflow:visible` | `100x100` | `100x55` | **`100x100`** |
| `padding-right:5px`, a 200px child, `overflow:hidden` / `visible` | `205` / `200` | `105` | **`205` / `200`** |
| a child at `margin-left:99.6px` of 10px | `110x50` | `100x50` | **`110x50`** |
| a child at `margin-left:99.4px` of 10px | `109x50` | `100x50` | **`109x50`** |
| a child at `margin-left:-30px` | `100x50` | `100x50` | `100x50` |

Four rules fall out of those numbers, and the suite pins each one:

- **The box answers its content at every `overflow` value**, `visible`
  included. It is not the scroll *container* that has a scrolling area, it is
  the box.
- **The padding box is the floor, and only a scroll container adds the trailing
  padding.** Content that fits answers the padding box; content that overflows
  answers the content, plus the padding on the far edge when the box has a
  scrolling area to hold it — `overflow` other than `visible`. So
  `padding:5px` around a 200x10 child is `210x60` under `overflow:hidden` and
  `205x60` under `overflow:visible`, while a fitting child is `110x60` either
  way. This rule cost a send-back: the first version generalised it from
  `overflow:hidden` probes alone, and the landing watch measured the
  `overflow:visible` half against Chromium `158.0.8127.0` (`p5` `205x60`, `pb`
  `100x100`).
- **Only the bottom-right extent counts.** Content past the top or the left edge
  cannot be scrolled to, so a negatively margined child adds nothing.
- **Rounded to nearest, not up.** `109.4` is `109`; `109.6` is `110`.

Two more rules came from the landing watch's second trial (21 December 2026),
which the first version of this phase got wrong:

- **An out-of-flow box belongs to its containing block.** Only a *positioned*
  element owns the absolutely positioned boxes inside it: a static `100x60`
  wrapper holding a box at `left:200px` answers `100x60`, not `240x180`, and a
  `position: fixed` box never counts at all. The walk carries, per frame,
  whether a positioned ancestor has already taken the box away from this one.
- **Overflow is measured against the content box, the answer's floor is the
  padding box.** A 130px child in a `width:100px` box with `padding-right:30px`
  overflows, and a scroll container answers `160` for it.

A form control's inner boxes are its own as well: an `<input>`'s value area and
arrow do not reach into an ancestor's scrollable overflow.

And one rule the box tree could not have answered: a descendant's **border** box
counts, not its margin box. The layout resolves a block wider than its containing
block by giving it a negative used margin, so a 200px child in a 100px box has a
margin box exactly 100 wide — while the browser answers 200. The measurement
ignores margins.

## What changed

- `src/js/DomElementBindings.cpp` — a `content_overflow()` helper walks the
  element's descendants (an explicit stack, skipping a subtree whose element
  clips its content, since what overflows a scroll container is reachable by
  scrolling *it*) and keeps the largest `right`/`bottom` off the padding-box
  origin. The two getters answer that extent: the padding box when it fits, the
  content when it overflows, and the content plus the trailing padding when the
  element is a scroll container.
- `include/litebird/dom/Element.hpp` — one bit in the rare block,
  `layout_clips`, with `set_layout_clips()`/`layout_clips()`. Whether a box clips
  is its computed style's fact and the element does not carry its own, so the
  layout pass records it.
- `src/layout/LayoutTree.cpp` — the box-to-DOM geometry walk sets that bit from
  `style->overflow` while it is already reading the style.

Measured at query time rather than stored, because the extent is a walk of the
descendants' final boxes: a block box's `dimensions` in the box tree carry its
containing block's width, while the element's rectangle is the used geometry
that agrees with the browser (finding 1295).

## Scoreboards

- `make test` — green, including the new suite.
- `make -j2 asan-suite SUITE=…` — green.
- `python3 tools/ci/check_docs.py`, `python3 tools/ci/check_rows.py` — green.

## Still open

Two layout differences that the numbers now expose, and that are **not** this
phase's: a flex item with `margin-left:-20px; width:140px; flex:none` in a 100px
container is 120 wide at `x=-20` in this engine and 140 wide at `x=-20` in
Chromium `158`, so a 100px flex container answers `100` here and `120` there;
and `<input style="width:100px">` is 100 wide here and 108 there (Chromium's
`width` on a control is the content box). Both are the layout's boxes, not the
measurement, and they need rows of their own.

The other half of the roadmap row: **scrolling**. `scrollTop` and `scrollLeft`
still answer `0` whatever is assigned, and the offsets move nothing that is
painted, so a box can now say how large the area it would scroll is without any
way to scroll it. Text that overflows its line box is not measured either: a
text box is as wide as the line it was set in, not as its glyphs, so `scrollWidth`
of a paragraph holding one long unbreakable word is its padding box where
Chromium answers the word's width (288px for a 22-character `w` run in a 100px
box, same session).
