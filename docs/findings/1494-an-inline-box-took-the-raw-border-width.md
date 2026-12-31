# An inline box took its raw border width under a style that draws nothing

**Finding 1494.** The rectangle of an inline box with a border whose style is `none`, or the
initial style, was as wide and tall as if the border were drawn. Chromium 158 gives it no room.

The reason is in `collect_items` (`src/layout/LayoutBox.cpp`): the inline's spacers, and the
test that says whether its box is painted, read `border_width` directly. A block reads
`painted_border`, which applies `used_border`: a width under a style that draws nothing is
zero, and a positive width under a hairline is one pixel. `all: initial`, `all: unset` and
`all: revert` reset the style to `none` and the width to `medium` (3px), so the raw read
gave 3px a side and 6px across. A plain `span { border-width: 3px }` did the same, which is
why the cause is the border and not `all`.

Measured on `main` `f6cf06b`, span rectangles 30.42 by 19 plain:

| span | Chromium 158 | engine before | engine after |
| :--- | :--- | :--- | :--- |
| `border-width: 3px`, no style | 30.42 by 19 | 36.42 by 25 | 30.42 by 19 |
| `all: initial` | 30.42 by 19 | 36.42 by 25 | 30.42 by 19 |
| `border: 3px solid`, `all: unset` | 30.42 by 19 | 36.42 by 25 | 30.42 by 19 |

The earlier `font-size` that row 33 names is not drawn: a span with `all: initial` and no
earlier declaration is the same wrong box. A block was never wrong this way, because a block
with a `border-width` and no style is 800 wide and 19 tall in both.
