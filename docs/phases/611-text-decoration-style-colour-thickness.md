# Phase 611 — the decoration longhands reach the painter

Task: `text-decoration-style`, `text-decoration-color` and
`text-decoration-thickness` were accepted and then dropped, and
`text-decoration-line` was dropped as well. Finding 611.

## 1. What was wrong

```html
<div style="text-decoration-line:underline">MM</div>
<div style="text-decoration:underline wavy red">MM</div>
<div style="text-decoration:underline dashed;text-decoration-thickness:4px">MM</div>
```

Before this phase the display list for those three boxes was:

- the first: **nothing**. `text-decoration-line` is in the list of supported
  properties, and `apply_longhand` has no branch for it, so the underline the
  author asked for was never set.
- the second: a solid underline in the element's colour at the default
  thickness. `wavy` and `red` were skipped by the shorthand parser, which read
  the one word it knew and ignored the rest.
- the third: a solid underline at the default thickness. `text-decoration-
  thickness` was not in the supported list at all, so the declaration was
  dropped in the parser before the resolver saw it.

`ComputedStyle` had no field for any of the three longhands. Phase 217 made the
three lines of `text-decoration` painted; this phase makes each of them look as
the element asks.

## 2. What changed

**Style** (`TextDecorationStyle`: `solid`, `double`, `dotted`, `dashed`,
`wavy`). The value is parsed as a longhand and as the shorthand's keyword. The
painter draws each line of the decoration in that style. The lines are made of
rectangles, because the display list has no stroke command:

| style | drawn as |
| :--- | :--- |
| `solid` | one rectangle, as before |
| `double` | two rectangles of one thickness, one thickness apart |
| `dashed` | dashes of three thicknesses, two thicknesses apart |
| `dotted` | round dots of one thickness, two thicknesses apart |
| `wavy` | one-pixel columns whose top edge follows a sine of half a thickness, period four thicknesses |

The dash, gap and wave sizes are the UA's choice, which CSS leaves open. A
`wavy` line is a sampled sine, not a curve: its columns are one pixel wide and
the edges are not anti-aliased.

**Colour** (`text_decoration_color_set`, `text_decoration_color`). The initial
value is `currentcolor`, which is stored as "not set" and resolved when the line
is painted, through `ComputedStyle::decoration_color()`. It is therefore not
copied from `color` at the time the declaration is read: a `color` declared
after `text-decoration-color: currentcolor` still reaches the line.

**Thickness** (`TextDecorationThickness`: `Auto`, `FromFont`, `Length`,
`FontRelative`). `auto` and `from-font` keep the UA thickness of 8% of the font
size, at least one pixel, which the underline always had. A length is in
pixels. A percentage and an `em` are stored as a factor of the element's font
size and multiplied by it when the line is painted, so the cascade's order does
not matter. A negative length or percentage is invalid and drops the
declaration.

**The shorthand.** `text-decoration` now reads every part it is given (line,
style, colour, thickness, in any order), and a value with a part it cannot read
is dropped whole, as the cascade does everywhere else. Omitted parts are reset.
So `text-decoration: underline double red 4px` followed by
`text-decoration: underline` leaves a solid, currentcolor, auto-thickness line.
`initial` and `unset` reset all five longhands. This is a change of behaviour:
`text-decoration: bogus underline` used to draw an underline and now draws none.

**The line longhand.** `text-decoration-line` is applied. It uses the same
parser as the shorthand's line keywords.

**Merging.** A decoration on an inline box is copied onto the text fragments
inside it (`LayoutBox.cpp`, the ancestor-merge path). It copies all five
longhands now, and two fragments are merged only when all five match.

**Cache.** The style cache's hash covers the five longhands, so two styles that
differ only in colour or thickness are not interned as one.

Files: `src/css/StyleResolver.cpp`, `include/litebird/css/StyleResolver.hpp`,
`src/css/CssParser.cpp` (the supported-property list), `src/render/PaintCommand.cpp`,
`src/layout/LayoutBox.cpp`, `tests/suites/611-text-decoration-style-colour-thickness.cpp`.

## 3. Result

The three boxes of section 1 now paint: the first an underline in the
element's colour; the second a wavy red line, which is what the author asked
for; the third a dashed line 4px thick. The solid underline of the 217 suite is
the same rectangle at the same place, so that suite's counts and positions are
unchanged.

Measured on the display list at 40px serif (thickness 3.2px):

| declaration | rectangles | what they are |
| :--- | :---: | :--- |
| `text-decoration-line:underline` | 1 | the underline, in `color` |
| `text-decoration:underline double` | 2 | lines at y and y + 6.4 |
| `text-decoration:underline dashed` | several | 9.6px dashes, 16px apart |
| `text-decoration:underline dotted` | several | 3.2px round dots, 6.4px apart |
| `text-decoration:underline wavy` | one per pixel | tops at y ± 1.6px |
| `… thickness:4px` | 1 | height 4 |
| `… thickness:10%` and `0.1em` | 1 | height 4 |

## 4. How it was verified

- `make -j2 build/test_suite` and the full unit run: **638 suites passed**, the
  637 of `main` and this phase's suite.
- The suite `611-…cpp` asserts each row of section 3, the colour rules
  (unset follows `color` at paint time, a later `color` still reaches the
  line, `rgb(0 0 255)` inside the shorthand, an invalid colour drops the
  declaration), the thickness rules (`10%`, `0.1em`, `auto`, `from-font`,
  negative), the shorthand (any order, invalid whole, reset of omitted parts,
  `none`, `initial`, `unset`), and the longhand line.
- `make render-conformance`: **71/72** reftest pages match their reference
  pixels with one more failing as recorded (the corpus's known failure), and
  **41/41** body-origin pages. No page changed.
- The sanitizer build: see the pull request. The suite is run alone there, and
  not the full `make asan`.

## 5. What is still open

- `text-decoration-underline-position` and `text-decoration-underline-offset`
  are not implemented: the underline is at the face's descent, as before.
- `from-font` takes the UA thickness, not the face's own underline size.
- A decoration does not propagate from a block to its inline descendants, and
  adjacent fragments of one line still get separate rectangles.
- ~~`inherit` is not taken from the parent for the decoration longhands.~~
  **Closed in Phase 633** (finding 633): the cascade records its parent for the
  duration of a resolve. (`border-style` is not covered by that phase.)
- `wavy` is sampled, not drawn as a curve or anti-aliased.
