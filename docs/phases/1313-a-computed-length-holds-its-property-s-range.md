# Phase 1313: a computed length holds its property's range

Row `docs/tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md`, its
"What is left" item "a math function in `width` or `height` is not resolved to a
length, and a negative one is not clamped" — the negative half,
[finding 1313](../findings/1313-a-negative-length-is-the-zero-the-property-clamps-to.md).

## What was wrong

A `calc()` that makes a negative is a declaration in Chromium 158 — the grammar
refuses a negative *number*, not a calculation that makes one — and its computed
value is the zero the property clamps it to. This engine kept the negative:

```
min-width: calc(1px - 3px)      here "calc(-2px)" / "-2px"   Chromium "calc(-2px)" / "0px"
padding-left: calc(1px - 3px)   here "calc(-2px)" / "-2px"            "calc(-2px)" / "0px"
font-size: calc(1px - 3px)      here "calc(-2px)" / "-2px"            "calc(-2px)" / "0px"
margin-left: calc(1px - 3px)    here "calc(-2px)" / "-2px"            "calc(-2px)" / "-2px"
```

and the layout used the negative where a page can see it: a box with
`padding-left: calc(1px - 3px)` put its child at -2,-2 and was 8 tall, where
Chromium's child stands at 0,0 in a box 10 tall; `width: calc(1px - 3px)` took
the containing block's width, as `auto` does, where Chromium's box is 0 wide; a
grid's `gap: calc(1px - 3px)` shrank two 10px rows to 18 where Chromium's are 20.

## The measurements

41 properties, `calc(1px - 3px)`; the ones that clamp, and four more shapes of
calculation. Read whole in Chromium 158.0.8127.0 before any code was written.
The split is in the finding: the sizes, paddings, drawn widths, type sizes,
gaps, radii and the rest answer `0px`; a margin, an inset, the two spacings, an
indent, `outline-offset`, `scroll-margin-*` and `text-decoration-thickness`
answer `-2px`.

| page | what it asks | readings | differ on `main` `0434ed3` | differ with this |
| :--- | :--- | ---: | ---: | ---: |
| `c7` | 34 properties × 5 shapes of calculation | 170 | 100 | **0** |
| `c5` | 41 properties, one shape (the screen that found the split) | 41 | 19 | 0 except two grammar gaps |
| `c6` | the used padding and the used `width` | 3 | 1 | 0 |
| `c9` | a grid's gap, a line's height, a radius | 5 | 1 | the line's height, below |

## What changed

1. **`src/js/DomStyleBindings.cpp`** — `length_refuses_negative(name)`, the
   measured table by name and by family, and `length_clamped_to_zero(text)`,
   applied where a longhand's computed value is settled. A percentage keeps its
   text: nothing waiting on a containing block is touched.
2. **`src/css/StyleResolver.cpp`** — the padding's edge on every side, the
   box's `width`/`height`/`min-*`/`max-*` (that stage's `auto` is `-1`, so the
   value is read against a sentinel no calculation makes and
   `calc(-1 * 1px)` is not mistaken for the keyword), and the three gap
   spellings.

## What is left

- A math function in `width`/`height`: the layout's own calculator knows
  `calc()`, `min()`, `max()` and `clamp()` and neither `abs()` nor `sign()`, so
  `width: abs(-4em)` is laid out as `auto`. The finding names it with its
  readings; row 907's file keeps the item.
- A line box's used height, which is a floor the font sets rather than the
  property: `line-height: 0` is a 5px line here and `4px` is 7. That is row
  117's neighbour, not a clamp, and the line-height half of this ladder is
  untouched.
- `vertical-align` in a calculation is dropped where Chromium keeps it, and
  `shape-margin` is no property here. Two grammar gaps the screen found.

## Checks

- `make -j2 test` — **1151/1151** suites, the new one included
  (`tests/suites/1313-a-negative-length-reads-its-zero.cpp`, six blocks).
- `diff-computed`, `diff-style-api`, `diff-declarations` — 0 disagreements each
  (2,646 / 4,340 / 5,937 graded answers).
- `make -j2 reference-diff` — 36 pages, 321 boxes, 0 disagree.
- `make -j2 wpt` — 9570/9824 subtests, 0 unlisted, the floor exactly.
