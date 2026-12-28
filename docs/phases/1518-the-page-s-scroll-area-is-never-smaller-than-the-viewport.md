# Phase 1518: The page's scroll area is never smaller than the viewport

Roadmap Wave 3 row 19 (*`overflow: auto` actually scrolls, `position: sticky`
robustness*): the page's own scroll area, which Phase 1408 made the window's
clamp and Phase 1495 gave the root's bottom padding. [Finding 1518](../findings/1518-the-root-is-floored-at-the-viewport.md)
found that the root's area had no viewport floor.

## What was wrong

`scroll_area` takes the padding box as the floor. For the root element that box
is the root's own box, so it is the viewport's width only when the root is
viewport-wide, and its content height otherwise. Chromium 158 floors the root's
area at the viewport on both axes.

| page | Chromium 158 | before | this head |
| :--- | ---: | ---: | ---: |
| `body { height: 100px }` in a 600px viewport: `scrollHeight` | `600` | `100` | **`600`** |
| `html { width: 300px }` in an 800px viewport: `scrollWidth` | `800` | `300` | **`800`** |
| `html { height: 100px }`: `scrollHeight` | `600` | `100` | **`600`** |
| `body` 700px tall: `scrollHeight` | `700` | `700` | **`700`** |

A page taller than its viewport answers its own height, as before, and a short
page's window clamp is `0` in both engines.

## The change

`scroll_area` keeps its previous answer and, for the document element only, takes
the larger of that answer and the viewport's width and height. The viewport is the
document's own, the one `innerWidth`/`innerHeight` answer.

## Agreement with Chromium

Measured in Chromium 158 and in this engine, before and after, in a 600px viewport
(the suite checks the same relations in its own viewport):

- The four rows of the table above, and `html { height: 100px }`.
- An absolutely positioned box at `top: 1500px` under a 100px body is left out
  here and counted in Chromium; see *Still open*.
- Phase 1495's page (`html` padding 50px top and 200px bottom over a 600px body):
  `scrollHeight` 850, window clamp 250, unchanged.

Suite `tests/suites/1518-the-page-s-scroll-area-is-never-smaller-than-the-viewport.cpp`
checks six of these against the root's own `clientHeight` and `clientWidth`. It
fails with the old `scroll_area` (three of six off) and passes with the floor.

## Still open

- **An absolutely positioned box whose containing block is the initial containing
  block is left out of the root's overflow.** A `position: absolute` box at
  `top: 1500px` under a 100px body answers `scrollHeight` 100 here and 1510 in
  Chromium 158. The static root hands its out-of-flow children to nothing (the
  `positioned_ancestor` rule in `content_overflow` treats the root as a static
  wrapper). Not claimed here.
- **The root's inline-end padding** stays out of the overflow in both engines
  (Phase 1495).
