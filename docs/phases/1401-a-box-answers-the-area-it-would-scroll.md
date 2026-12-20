# Phase 1401: A box answers the area it would scroll

Roadmap Wave 3 row 19 (*`overflow: auto` actually scrolls*), the measuring half
of it, [finding 1401](../findings/1401-scrollwidth-answered-the-padding-box.md).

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
| `padding:5px` around a 200px child | `210x60` | `110x60` | **`210x60`** |
| `padding:5px` with nothing in it | `110x60` | `110x60` | `110x60` |
| `padding-bottom:5px`, a 100px child | `100x105` | `100x55` | **`100x105`** |
| a child at `margin-left:99.6px` of 10px | `110x50` | `100x50` | **`110x50`** |
| a child at `margin-left:99.4px` of 10px | `109x50` | `100x50` | **`109x50`** |
| a child at `margin-left:-30px` | `100x50` | `100x50` | `100x50` |

Four rules fall out of those numbers, and the suite pins each one:

- **The box answers its content at every `overflow` value**, `visible`
  included. It is not the scroll *container* that has a scrolling area, it is
  the box.
- **The padding box is the floor, the trailing padding the ceiling.** Content
  that fits answers the padding box; content that overflows answers the content
  plus the padding on the far edge — but only then, which is why `padding:5px`
  around a fitting child is `110x60` and not `115x65`.
- **Only the bottom-right extent counts.** Content past the top or the left edge
  cannot be scrolled to, so a negatively margined child adds nothing.
- **Rounded to nearest, not up.** `109.4` is `109`; `109.6` is `110`.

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
  origin. The two getters answer that extent, with the trailing padding added
  when the content overflows.
- `include/litebird/dom/Element.hpp` — one bit in the rare block,
  `layout_clips`, with `set_layout_clips()`/`layout_clips()`. Whether a box clips
  is its computed style's fact and the element does not carry its own, so the
  layout pass records it.
- `src/layout/LayoutTree.cpp` — the box-to-DOM geometry walk sets that bit from
  `style->overflow` while it is already reading the style.

Measured at query time rather than stored, because the extent is a walk of the
descendants' final boxes: a block box's `dimensions` in the box tree carry its
containing block's width, while the element's rectangle is the used geometry
that agrees with the browser (finding 1401).

## Scoreboards

- `make test` — green, including the new suite.
- `make -j2 asan-suite SUITE=…` — green.
- `python3 tools/ci/check_docs.py`, `python3 tools/ci/check_rows.py` — green.

## Still open

The other half of the roadmap row: **scrolling**. `scrollTop` and `scrollLeft`
still answer `0` whatever is assigned, and the offsets move nothing that is
painted, so a box can now say how large the area it would scroll is without any
way to scroll it. Text that overflows its line box is not measured either: a
text box is as wide as the line it was set in, not as its glyphs, so `scrollWidth`
of a paragraph holding one long unbreakable word is its padding box where
Chromium answers the word's width (288px for a 22-character `w` run in a 100px
box, same session).
