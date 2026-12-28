# Finding 1313 — a negative length the property has no room for is the zero it clamps to

Row 907's "What is left" named a half of this: "**A math function in `width` or
`height` is not resolved to a length, and a negative one is not clamped**". The
negative half was asked of 34 properties and mended here; the math function is
still open, below.

```
min-width: calc(1px - 3px)      here "calc(-2px)" / "-2px"    Chromium 158 "calc(-2px)" / "0px"
padding-left: calc(1px - 3px)   here "calc(-2px)" / "-2px"              "calc(-2px)" / "0px"
font-size: calc(1px - 3px)      here "calc(-2px)" / "-2px"              "calc(-2px)" / "0px"
margin-left: calc(1px - 3px)    here "calc(-2px)" / "-2px"              "calc(-2px)" / "-2px"
```

## What the browser does

A calculation that makes a negative is a **declaration** in both references —
the grammar refuses a negative *number*, not a calculation that makes one — and
its computed value is the zero where the property has no room for a negative.
41 properties were read with `calc(1px - 3px)` and the ones that clamped with
four more shapes (`calc(0px - 2em)`, `min(1px - 3px, 2px)`,
`clamp(-9px, 1px - 3px, 0px)`, `calc(-1 * 5px)`), whole in Chromium
158.0.8127.0 before any code was written:

| answers `0px` | answers `-2px` |
| :--- | :--- |
| `width`, `height` | `margin-*`, `margin-inline-*` |
| `min-width`, `min-height`, `max-width`, `max-height` | `top`, `left`, `inset-block-start` |
| `padding-*`, `padding-inline-*`, `padding-block-*` | `outline-offset` |
| `border-*-width`, `outline-width`, `column-rule-width` | `letter-spacing`, `word-spacing` |
| `font-size`, `line-height` | `text-indent` |
| `gap`, `row-gap`, `column-gap`, `border-spacing` | `scroll-margin-top` |
| `border-*-radius`, `column-width`, `stroke-width`, `perspective`, `tab-size`, `flex-basis` | `background-position-x`, `text-decoration-thickness` |

The **used** value is the zero as well, and that is what a page sees: a box with
`padding-left: calc(1px - 3px)` is as tall as its content and its child stands
at 0,0 — this engine put the child at -2,-2 and made the box 8 tall — and
`width: calc(1px - 3px)` is a box 0 wide, where this engine gave it the
containing block's width, as `auto` does. A grid's `gap: calc(1px - 3px)` is
two 10px rows 20 tall here now, where the negative gap made them 18.

## What the engine does now

- `src/js/DomStyleBindings.cpp`: `length_refuses_negative(name)` — the table
  above, by name and by family (`padding-*`, `border-*-width`) — and
  `length_clamped_to_zero(text)`, applied where a longhand's computed value is
  settled. A percentage keeps its text, so nothing waiting on a containing
  block is touched.
- `src/css/StyleResolver.cpp`: the padding's own edge on every side, the box's
  `width`/`height`/`min-*`/`max-*` (`-1` is that stage's `auto`, and the value
  is read against a sentinel no calculation makes, so `calc(-1 * 1px)` is not
  mistaken for the keyword), and the three gap spellings.

**100 of the 170 readings differed on `main` `0434ed3`; none differ with this.**
The suite pins 23 clamped properties, 9 that keep the negative, five shapes of
calculation, the used padding and width, and the gap.

## What is left

- **A math function in `width`/`height` still is not a length.** The layout's
  own calculator (`StyleResolver::parse_calc_primary`) knows `calc()`, `min()`,
  `max()` and `clamp()` and neither `abs()` nor `sign()`: `width: abs(-4em)`
  reads back `abs(-4em)` and is laid out as `auto` (800px) where Chromium answers
  `64px`, and `width: calc(abs(4em))` computes `0px` where it answers `64px`.
  Phase 1289 gave the two functions their folded echo and the computed reader
  its answer; the layout's parser is the next place, and it is a lane of its
  own.
- **A line's used height is wrong whatever `line-height` says**: `line-height:
  0` gives a 5px line here and 0 there, `4px` gives 7 and 4 — a floor the line
  box takes from the font, not from the property. That is row 117's neighbour
  (`docs/tasks/…-an-inline-boxs-rectangle-is-as-tall-as-its-line-height.md`)
  and not this clamp.
- **`vertical-align: calc(1px - 3px)` is dropped here** and kept by Chromium
  (`-2px`), and `shape-margin` is no property of this engine at all
  (Chromium: `0px`). Two grammar gaps the screen turned up; neither is a clamp.

Measured on `main` `0434ed3` and with this change, against Chromium 158.0.8127.0
in the sandbox (`tools/watch/chrome.sh`); the pages are `/tmp/bf/c5.js`,
`c6.js`, `c7.js`, `c9.js`.
