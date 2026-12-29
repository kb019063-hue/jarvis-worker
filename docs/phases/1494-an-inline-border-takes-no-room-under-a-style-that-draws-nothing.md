# An inline border takes no room under a style that draws nothing

**Phase 1494** makes an inline box take its border from the used width, as a block does.
A `border-width` under a `border-style` that draws nothing (`none`, or the initial style)
takes no room, whatever the width. Before, an inline read the raw `border-width`, so the
initial `medium` (3px) stood under a styleless edge: a span with `all: initial`,
`all: unset` or `all: revert` was 6px wider and 6px taller than in Chromium 158, and so was
a span with `border-width: 3px` and no style. Finding 1494 says why.

This phase is row 33 of the board (`docs/tasks/861-...md`), narrowed. Its first three cases,
that `all: revert` and `all: unset` leave an earlier `font-size`, `color` or `background-color`
of the same rule drawn, do not reproduce on `main` `f6cf06b` and are not changed here. What
was left of the row is the inline border, which is what this phase fixes.

What changed, in two files:

- `src/layout/LayoutBox.cpp`, `collect_items` for an inline box: the spacers that carry its
  padding and border, and the `has_bdr` test, read `used_border(border_width, border_style)`.
- `src/layout/LayoutTree.cpp`, the inline fragment rectangles: `spacer_painted`, the vertical
  edges and the horizontal grow read the same used width.

Blocks already read it (`painted_border`), so an inline and a block now agree.

## Verification

- Chromium 158.0.0 and the engine agree on every case of the probe
  (`.scratch-next/r33/`, not committed): plain spans and spans with a solid, dotted, double,
  one-side or `0.5px` border, a `none` border with padding, `all: initial`, `unset` and
  `revert` on a span with and without an earlier border, and a `div` with `all: revert`.
- The suite `tests/suites/1494-an-inline-border-takes-no-room-under-a-style-that-draws-nothing.cpp`
  holds those rectangles as their difference from a plain span, so it does not depend on the
  font the text is measured in.
- `make test` is exit 0 with 1287 `PASSED` lines, the new suite among them.
- `make reference-diff` is 36 pages and 321 boxes, 0 disagree. `make render-conformance` passes.
  The web-platform-tests reftests are 502 pairs: 368 agree and 134 disagree, the ledger's
  numbers, with the same pairs failing as before.

## Still open

- `all: inherit` on an inline span. Chromium makes the span a block (it inherits the block's
  `display`); the engine keeps it inline and measures it 6px short. The `all` keyword's
  `inherit` is not the cascade row 33 asks about.
- `font-family` and `font-size` text widths differ from Chromium by under a hundredth of a
  pixel on some faces (`serif`, 30px). That is the font's own measuring, not a border.
