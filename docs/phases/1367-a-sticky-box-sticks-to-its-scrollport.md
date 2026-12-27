# Phase 1367: A sticky box sticks to its scrollport

Roadmap Wave 3 row 19 (*`overflow: auto` actually scrolls, `position: sticky`
robustness*), the second half of the row,
[finding 1367](../findings/1367-sticky-was-a-word-the-cascade-dropped.md).
Phase [1295](1295-a-box-answers-the-area-it-would-scroll.md) measured the
scrolling area and Phase [1355](1355-a-scroll-offset-moves-what-the-box-holds.md)
made the offsets move; this phase is what a sticky box does while they do.

## What was wrong

`position` had four values in the cascade:

```cpp
enum class Position : uint8_t { Static, Relative, Absolute, Fixed };
```

The parser's keyword list had five — `add("position", {"static", "relative",
"absolute", "fixed", "sticky"})` — so a page could write `position: sticky`, it
validated, `getComputedStyle` echoed it back from the declaration, and the
cascade dropped it on the floor: the box stayed `static` and scrolled away.

| `scrollTop` of a 100px `overflow: hidden` port, 300px of content, `top: 10px` on a 20px box | Chromium 158 | before | this head |
| :--- | ---: | ---: | ---: |
| 0 (nothing scrolled yet) | `10` | `0` | **`10`** |
| 50 | `10` | `-50` | **`10`** |
| 150 | `10` | `-150` | **`10`** |
| 280 (the containing block's end) | `0` | `-280` | **`0`** |
| 290 | `-10` | `-290` | **`-10`** |
| 400 (clamped to 320 by the area) | `-40` | `-320` | **`-40`** |

Note the first row: the inset moves a sticky box *before* anything scrolls.

## What a sticky box is

CSS Position 3 §3.4. It stays in flow — `is_out_of_flow()` is still only
`absolute` and `fixed`, so the layout that placed it is untouched — and it is a
containing block and a layer like `relative`, which `is_positioned()` already
says for anything but `static`. `Sticky` is the enum's fifth value, and the four
before it keep their numbers because `Element::layout_position` stores the enum
as its number (`Sticky` is `4`).

The layout solves the box's used insets from the computed style — a percentage or
a `calc()` against the box's own size — into the element, and the **shift is
worked out where the box is measured**, like the scroll offset is: the smallest
offset that brings the box inside its scrollport's *sticky view rectangle* (the
port's padding box, inset by the box's own `top`/`right`/`bottom`/`left`), clamped
so the box never leaves its containing block. A sticky ancestor moves its
descendants with it, exactly as a scrolled one does, in the same walk.

Two rules the measurements settled, neither of them obvious from the spec's
prose:

- **When the containing block *is* the scrollport, the box travels the port's
  whole scrollable content**, not the height its `height` names: a `top: 200px`
  box in a 100px port holding 300px of content answers `400` at rest, and a
  nested box stays exactly where it was at every offset up to the port's end.
- **An inline-level box's containing block is the line it sits in**, so the
  horizontal clamp is the line's width and not the block's: a sticky
  `inline-block` in a `nowrap` line keeps `x: 15` at every `scrollLeft`.

## Still open

- **Nothing is painted at the shift.** As with the scroll offset, the terminal
  renderer draws the layout's boxes, so a page *measures* its sticky box where it
  sticks and paints it where the flow put it.
- **A sticky box whose scrollport is the viewport** does not stick: with no
  clipping ancestor there is no shift, where a browser sticks it under the
  document's own scroll.
- **`top` and `bottom` together** are not combined: the near edge wins and the
  far one is a fallback, which is the smaller half of §3.4.1's rule.
- **A sticky box inside a transformed or `zoom`ed ancestor** is not compensated:
  the shift is computed in layout pixels and the box's own zoom is applied
  nowhere in it.
