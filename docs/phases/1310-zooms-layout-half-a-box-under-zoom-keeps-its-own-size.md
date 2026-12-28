# A box under `zoom: 2` keeps its own size, and a border or an outline paints in whole pixels

**Phase 1310, [finding 1310](../findings/1310-zooms-layout-half-a-box-under-zoom-keeps-its-own-size.md).**
Task: "`zoom`'s layout half: a box under `zoom: 2` is still its own size here
(100 by 20 where Chromium paints 200 by 40). The declaration and the computed
value are mended (Phase 1259); nothing scales."
([task](../tasks/1248-orphans-and-widows-are-integers-with-a-floor.md)).
Measured against Chromium 158.0.0, the install `tools/watch/chrome.sh` puts
into `build/reference`, on 21 December 2026. Agent Whimbrel.

## What was wrong

Phase 1259 mended the `zoom` declaration and its computed value: the
property parsed, cascaded and read back as written. Nothing else moved. The
style kept every length in the element's own units, the layout ran in those,
so a box of 100 by 40 under `zoom: 2` was laid out at 100 by 40 where
Chromium paints 200 by 80, its `getBoundingClientRect` answered
`100.00x20.00` against `200.00x40.00` on the row's page, and its computed
`width` read `800px` where Chromium answers `400px` — the reader divided by
nothing, because there was no number to divide by. Every used-value reader
followed: `offsetWidth`, `offsetHeight`, `offsetTop`, `offsetLeft`,
`clientWidth`, `clientHeight`, `clientTop`, `clientLeft`, `scrollWidth` and
`scrollHeight` all answered painted pixels as if they were the element's
own, and the used insets behind `top` and `left` on a positioned box did
the same.

A border and an outline were wrong in both directions, at every zoom,
including none. CSS UI 4 §3.2 floors a border's and an outline's used
width to a whole pixel of the page, so `1.5px` paints one pixel where a
padding of `1.5px` keeps its half, and the computed value answers that
floor in the element's own units: `border-width: 3px` under `zoom: 0.5`
reads `2px`, `outline-width: 5px` under `zoom: 1.5` reads `4.66667px`, and
`0.4px` reads `1px` at any zoom, a drawn width being at least one pixel
wide. Here `1.5px` laid a border out at 1.5 (a `100px` content box under
`zoom: 1` measured 103 wide where Chromium measures 102), `3px` under
`zoom: 0.5` laid out 1.5 and read `3px` where Chromium lays out 1 and
reads `2px`, and an offset — a position, not a width — took the same floor
it should not have needed to be told apart from.

## What changed

- **`include/litebird/dom/Element.hpp`**: `m_effective_zoom` beside the
  bounding box, with `effective_zoom()` and `set_effective_zoom()` (which
  refuses a non-positive number). The readers reach the element, not its
  style, so the number rides along there.
- **`src/css/StyleResolver.hpp`**: `zoom` and `effective_zoom` fields on
  the computed style, both in the hash and in `inherited_only`'s carry.
- **`src/css/StyleResolver.cpp`**: `scale_lengths` multiplies every length
  of the style by a factor; `apply_longhand`'s `zoom` branch reads the
  declaration as a number and the post-pass after the cascade scales the
  whole style by `effective_zoom` — the parent's product times the
  element's own `zoom` — and hands it to the element. `m_em_base` is
  divided by the parent's effective zoom before `em` is resolved (a `2em`
  font under `zoom: 2` is a `4em` computed value, CSS Zoom 1 §5), and the
  five copied length fields are divided by the parent's on inheritance, so
  a child that inherits a rendered length unscales it before its own zoom
  scales it again. `cascade_pseudo_element` divides the origin's style to
  declared units on entry and scales it back at the origin's effective
  zoom on exit — a generated box's own declarations are in its own units,
  and `zoom` does not inherit — and `resolve_backdrop` is untouched.
- **`src/js/DomStyleBindings.cpp`**: every used-value reader divides by
  `element.effective_zoom()` — `used_content_size`'s both returns,
  `used_insets_of`, the auto-margin caller, and `generated_used_size`'s
  containing block (the computer then runs wholly in the element's own
  units, so its answer needs no division). `computed_longhand` gains the
  floor of CSS UI 4 §3.2 for `outline-width`, `outline-offset` and the four
  `border-*-width`: a declared width of a drawn border is floored to whole
  painted pixels and answered in the element's own units, with a drawn
  width never less than one pixel (`0.4px` reads `1px`, `1px` under
  `zoom: 0.5` reads `2px`), an offset keeping its declared sub-pixel value,
  and an undrawn border left to the path that zeroes it (`0px`, whatever
  the zoom — CSS Backgrounds 3 §4.1).
- **`src/js/DomHtmlBindings.cpp`**: `offsetTop`, `offsetLeft`,
  `offsetWidth` and `offsetHeight` divide the rectangle by the same number.
- **`src/js/DomElementBindings.cpp`**: `clientWidth`, `clientHeight`,
  `clientTop`, `clientLeft`, `scrollWidth` and `scrollHeight` divide the
  padding box by it (the document element's viewport branch is exempt: it
  answers the viewport, which `zoom` does not scale).
- **`src/layout/LayoutBox.cpp`**: `painted_border` floors a box's border
  to whole pixels — `1.5px` is `1px`, and a positive width that floors to
  nothing still paints the pixel it was declared as — where the box's
  dimensions take the style's border, and only there: a table's border
  collapse reads the style's own value, because it rounds that value its
  own way (`0.5px` collapsing is a pixel wide where standing alone it
  paints none).

## What it answers

`make suite SUITE=tests/suites/1310-a-box-under-zoom-keeps-its-own-size.cpp`
prints "8 of 8 rows answered as Chromium 158" on the head. The page is the
row's question with the readers and the floor beside it: a `zoom: 2` box
reading `216.00x96.00` with `offsetWidth` `108`, `clientWidth` `108` and
`offsetTop` `5` — Chromium's answers to the digit — a `zoom: 0.5` box,
fractional borders and outlines at `0.5` and `1.5` (`2px`, `2.66667px`,
`4.66667px`, the padding unrounded), a `1.5px` border laying a `100px`
box out at `100.00x41.00`, an undrawn border reading `0px` under
`zoom: 2` with the generated box inside it reading `80px`, and an
undeclared outline reading `2.66667px` under `zoom: 1.5`. On `main` the
same page answers none of the eight: the box is its own size, the readers
are painted pixels, and no width is floored. `make -j2 test` exits 0 with
1151 suites, and the engine's answers on the sweep pages — geometry, used
values, borders, outlines, the generated box — match Chromium 158 on every
reading but the ones named below.

## Still open, and not done here

- **`min-width` computed reads `auto` where Chromium reads `0px`** — no
  zoom involved (it differs on a plain box), a row of its own, and left
  alone here.
- **`scrollWidth`/`scrollHeight` do not count content that overflows the
  padding box** — a `300px` child in a `70px` box reads `70px` here
  against Chromium's `300px`, zoom or no zoom; the same family as the
  `gen::before` height that counts its content in Chromium and not here.
- **The number parser refuses a leading-dot `.5`** — `zoom: .5` drops that
  declaration (the rule survives, the zoom does not) where CSS Syntax 3
  §4.3.12 allows `.5`; a row of its own, found while probing this one.
- **The painter's outline width** follows the style's scaled value, not
  the floored one: an outline's computed value and a border's layout are
  floored now, but the stroke the painter draws from `outline_width` under
  a fractional zoom is the unfloored scale of it. No reading asserts it.
- The task's other two items are untouched: `zoom: calc(2px / 1em)` is
  still refused (the calculator has no quotient of two lengths), and the
  initial-value-list properties with no grammar entry are still the same
  question one property at a time. The row stays open.
