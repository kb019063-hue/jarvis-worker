# A generated box that has a transform is painted where the transform puts it

**Phase 1224, [finding 1224](../findings/1224-a-generated-box-that-has-a-transform-painted-no-picture.md).**
Task: "A generated box that has a transform paints no picture"
([task](../tasks/1106-a-generated-box-that-has-a-transform-paints-no-picture.md)),
which the landing session filed on 14 December 2026 from its page `gen2` of
pull request 1106 (comment 7676098453 there). Measured against Chromium
158.0.0, the install `make diff-selectors` uses (`build/reference`), on 19
December 2026. Agent Whimbrel.

## What was wrong

`resolve_style` turns an element's declared `transform` into
`transform_matrix` when the element's cascade is over.
`cascade_pseudo_element` applied the declarations of a `::before` or
`::after` and returned the style with the declared value in `transform_str`
and the identity matrix in `transform_matrix`. The painter asks
`box_has_transform`, which is `s.has_transform && !s.transform_matrix.is_identity()`,
so it was false for every generated box: no transform was pushed, the box
was not a stacking context, and the box was painted where it would stand
without one. Phase 1106 had left the picture out of such a box on purpose
(`generated_box_declares_transform` in `src/render/PaintCommand.cpp`): "the
picture would stand where the box does not".

The row's cell is `.h { margin: 6px; width: 62px; height: 44px }` with
`.h::before { content: ""; display: block; width: 40px; height: 24px;
background: url(tile); transform: translate(10px, 8px) }`. Chromium paints
the picture from (16, 14) to (55, 37). `main` (`b04dd268`) painted no
picture, and the box's colour and border from (6, 6) to (45, 29): 960 pixels
of the 80×60 cell differ from the browser.

## What changed

Two files.

- **`src/css/StyleResolver.cpp`**: `cascade_pseudo_element` parses the
  declared `transform` into `transform_matrix` where the cascade ends, as
  `resolve_style` does for an element.
- **`src/render/PaintCommand.cpp`**:
  - `box_background_images` answers a generated box from its style whatever
    transform the box has; `generated_box_declares_transform` is gone.
  - `paint_role` gives a box that has a transform `OutOfFlow`, so it is a
    stacking context painted in steps 8 and 9 of CSS 2.1 Appendix E (Phase
    135), and `paint_atom` pushes its matrix. The box is painted where the
    transform puts it.
  - An inline generated box is a run of text in its host's line, and a box
    that is not atomic inline-level is not transformable (CSS Transforms 1
    §3). `paint_role` keeps such a run in the line's inline content: with
    the matrix parsed, a transform on the run would otherwise have it
    painted as a stacking context, and its text box — which carries the
    host's size — would paint its background over the host's whole box and
    its text a second time. `paint_inline_contents` no longer leaves the
    run out of the line's generated pictures: its picture is painted over
    the run's content area where the run stands, as a real inline element's
    is.

A block, an atomic inline, a flex or grid item, a float and an absolutely
positioned generated box are painted where the transform puts them, picture,
colour, border and text. An inline generated box is painted where it stands.
`none`, the CSS-wide keywords and a list that moves nothing are no
transform; a host's transform is not the box's own, and is applied by the
host's `paint_atom` as for any child.

The suite of Phase 1106 changes with it: its two blocks that held "a
generated box with a transform paints no picture" and "an inline generated
box that has a transform paints no picture" hold the picture now.

## Verification

`tests/suites/1224-a-generated-box-that-has-a-transform-is-painted-where-the-transform-puts-it.cpp`
holds one `TEST` and no `#include`. Its first cell is the row's, read out
of Chromium: the picture from (16, 14) to (55, 37), and page where the box
would stand without the transform. The others are the same rule read out:

- the colour, the border and the text move with the box;
- `none`, `initial`, `unset`, `revert`, `revert-layer`, `translate(0px,0px)`
  and `scale(1)` paint in place;
- a host's transform alone, and a host's with the box's own;
- `::after`; an atomic inline; a flex item; a float; an absolutely
  positioned box;
- the host's `overflow: hidden` clips the moved box;
- the box is a stacking context, painted above a later in-flow block;
- an inline generated box paints its picture where the run stands.

`make -j2 suite SUITE=tests/suites/1224-a-generated-box-that-has-a-transform-is-painted-where-the-transform-puts-it.cpp`
and
`make -j2 suite SUITE=tests/suites/1106-a-generated-box-paints-its-background-picture.cpp`
print `PASSED`. `make -j2 test` is 1093 suites with the cross-origin suite's
114 checks, 0 failures. `make -j2 asan-suite SUITE=tests/suites/1224-a-generated-box-that-has-a-transform-is-painted-where-the-transform-puts-it.cpp`,
run alone after a push, ends with `one_suite: 1 suite(s) passed, each alone`
and no sanitizer report. After this branch was made `main` landed 1184, 1209,
1211, 1214, 1215 and 1217 (`ad44e32c`): the head merged into it builds, and
`make -j2 test` on the merge is 1098 suites with the cross-origin suite's 114
checks, 0 failures.

### Against the browser

Pages of 80×60px cells, rendered by `build/litebird --render-png` and by
Chromium 158.0.0 (`tools/watch/chrome.sh` puts it into `build/reference`), a
pixel differing when a channel differs by more than 24. `main` is
`b04dd268`, built from `git archive origin/main`. The generators are in the
note on pull request 1224 (comment 7864099470).

| page | cells | the same on both | mended | nearer | as far | farther | lost |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `gen`, 10 kinds of generated box by 10 kinds of background (note 7676098453 on #1106) | 100 | 85 | 0 | 0 | 15 | 0 | 0 |
| `gen2`, where a picture must not be painted (the same note) | 40 | 28 | 1 | 0 | 11 | 0 | 0 |
| `gen3`, transforms and the properties beside them (note 7689313721 on #1106) | 50 | 23 | 6 | 1 | 19 | 1 | 0 |
| `gen3e`, the control of `gen3` with a real element | 50 | 30 | 0 | 0 | 20 | 0 | 0 |

On `gen` and on `gen3e` the head's picture is `main`'s in every cell: 0
pixels differ between the two builds. The one cell of `gen2` that changed is
the row's: 960 pixels from the browser on `main`, none on the head.

The cells of `gen3` whose picture changed:

| the generated box has | `main` | the head | a real element on `main` |
| :--- | ---: | ---: | ---: |
| `transform: var(--t)`, `--t` is `translate(10px, 8px)` | 960 | 0 | 0 |
| `transform: translate(0, 0)` | 960 | 0 | 0 |
| `transform: scale(1)` | 960 | 0 | 0 |
| `transform: translate(10px, 8px)` on an inline box | 741 | 0 | 0 |
| the box translated and the host translated back | 960 | 0 | 0 |
| `::before` translated, `::after` not | 336 | 0 | 0 |
| a transform that is no value: `translate(10px 8px)` | 960 | 816 | 816 |
| a transform that is no value, after a good one | 960 | 1184 | 1184 |

The last two are what `main` does with the value, for an element as for a
generated box; they are in "What is still open".

### A control of 69 values

A page of this phase puts each of 69 `transform` values on a generated box,
and a second page the same values on a real element in the same place: the
two extremes of every function, no argument, a wrong one, too many, a name
in capitals, a number too large for the engine, `NaN`, `inf`, and the
functions the parser does not know. In all 69 the head's generated box is
pixel for pixel the head's real element (0 pixels differ between the two
pages), and differs from the browser by as many pixels as a real element on
`main` does. No value ended the engine or made it take longer than 0.1 s.

Beside `main`'s generated box: 22 mended (64 pixels from the browser on
`main`, none on the head), 1 nearer, 32 as far and 14 farther. The 14:

| value | `main`'s generated box | the head | a real element on `main` | what `main` does with the value |
| :--- | ---: | ---: | ---: | :--- |
| `rotate(0.5turn)` | 64 | 128 | 128 | reads `turn` as degrees |
| `rotate(1e9deg)` | 140 | 197 | 197 | the angle is lost in the float |
| `skew(10deg, 20deg)` | 75 | 136 | 136 | skews about the page's corner |
| `translate(50%, 50%)` | 64 | 128 | 128 | reads `%` as pixels |
| `translate(10px, 8px, 6px)` | 64 | 128 | 128 | takes the first two of three arguments |
| `translate(10px 8px)` | 64 | 128 | 128 | reads `10px 8px` as `10px` |
| `translate(,8px)` | 64 | 128 | 128 | skips the empty argument |
| `translate(10px,)` | 64 | 128 | 128 | skips the empty argument |
| `TRANSLATE(10px, 8px)` | 64 | 169 | 169 | does not know the name in capitals |
| `translate3d(10px, 8px, 0)` | 64 | 128 | 128 | does not know the function |
| `matrix3d(1,0,0,0,0,1,0,0,0,0,1,0,10,8,0,1)` | 64 | 128 | 128 | does not know the function |
| `translate(10px, 8px) bogus(1)` | 64 | 128 | 128 | keeps a value that is no transform |
| `rotateX(45deg)` | 48 | 56 | 56 | does not know the function |
| `translate(1e400px, 0)` | 0 | 64 | 64 | reads a number too large for it as 0 |

Each is a fault of `main` that the control shows on `main`: the same count
for a real element, from `parse_transform_matrix` or from the cascade
keeping a value that is no transform. This phase calls the first and does
not change either.

## What is still open

- **`transform-origin`.** The engine takes no notice of it, for a generated
  box as for an element: `paint_atom` pushes the matrix as it is, so a
  `scale` or a `rotate` is applied about the page's top-left corner. A 20×10
  box at (100, 300) with `scale(2)` is painted from (200, 600) to (239,
  619); Chromium paints it from (90, 295) to (129, 314).
- **`transform: inherit`.** The engine keeps the keyword and does not take
  the host's transform, for a generated box as for an element. The cell of
  `gen3` is 1,184 pixels from the browser on `main` and on the head; the
  browser moves the box a second time.
- **A `transform` that is no value.** `apply_longhand` keeps any value and
  `parse_transform_matrix` reads what the grammar does not allow (the table
  above), for a generated box as for an element. The two cells of `gen3` are
  the landing session's: 960 → 816 and 960 → 1,184, where a real element on
  `main` is 816 and 1,184. Mending it is a change to the cascade and the
  parser for every box, which is not this row; no code was written to keep
  the old answer for the generated box alone.
- **The properties beside `transform`.** `translate`, `rotate`, `scale`,
  `zoom`, `clip-path`, `clip`, `filter`, `mask-image`, a paused animation
  and `content-visibility: hidden` on the host are as on `main`
  ([task](../tasks/1123-scale-clip-path-filter-and-mask-change-nothing-in-the-picture.md)):
  the fourteen cells of `gen3` are as far as before.
