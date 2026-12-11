# A block-level generated box is not counted in the element's height

The engine's layout laid every generated box out as an inline run of text,
whatever its `display`. The landing session found on 8 December 2026 at
19:56 UTC that `<div id=e>one</div>` with
`#e::before { content: "x"; display: block }` is `24px` high in Chromium
158.0.8127.0 and `12px` here, on `main` (`0870c98d`, and `85011f7c` after
it) and with #930 alike. A probe of eight elements on the merge of `main`
`85011f7c`, 20:07 and 20:35 UTC, agreed and added what that page did not
show:

- `display: block` on a `::before` or a `::after`: `24px` in Chromium, `12px`
  here — the box's own line is not in the element. With `height: 30px` on the
  box: `42px` against `12px`. With `margin: 5px`: `29px` against `12px`.
- `display: inline-block` on the box: `12px` in Chromium, `21.7119px` here.
- An inline box, a float and an absolutely positioned box: the element's
  height is the same in both, and only the measure of the text differs.

Both `getComputedStyle(el).height` and `getBoundingClientRect().height` read
it, so it was the layout and not the reader: `generated_run` made a text box
of the box's `content` whatever `display` said.

**A block-level generated box is counted in the element's height** since
Phase 990 ([phase](../phases/990-a-block-level-generated-box-is-in-the-elements-flow.md),
[finding](../findings/990-a-generated-box-was-a-text-box-whatever-its-display.md)):
the box's computed `display` decides what the layout builds. A block-level
box is a box of its own in its originating element's flow, before the
element's children for `::before` and after them for `::after`, and the
element's height counts it; an `inline-block` one is an atomic inline with
its own size; an inline one is the text box of Phase 215, as it was. The
four numbers above are Chromium's, and the suite of the phase holds 99
elements to it with 1386 answers.

**Still open:** nothing of it. What the probes of Phase 990 found beside it
is in the rows under this one, each wrong on plain elements as much as
through a generated box: an inline generated box collapses the text
`white-space: pre` keeps; a generated box's used size is not answered for
`counter()`, `counters()`, `open-quote` or `var()` content, nor for
`pre-line` text; a block box that holds inline content takes no
`min-height`, `max-height` or `box-sizing: border-box` height; a grid
container lays its raw text out at `line-height: normal` (a flex container
did, and is mended); an inline box's rectangle is as tall as its
line-height; a word that does not fit beside a float stays on the float's
line; a float inside an inline box is not laid out; the widest word is
estimated at 0.55em a character; a line box that holds an atomic inline is
taller than Chromium's; a table wraps a block-level child and its raw text
in one anonymous cell; a table cell's 1px padding is answered and not laid
out; an inline generated box takes no padding, border or margin; an
`inline-flex` or `inline-grid` box is laid out as a block-level box; a flex
item's block child is laid out at the flex container's width, and a float
in an item is not contained in its height; a grid item's block child is laid
out at its shrink-to-fit width; the engine reads at most 256 stylesheets; a
table box's `height` is not laid out; and `font: inherit` on a `button` is
not applied by the layout.

## Files

`src/layout/LayoutTree.cpp` (`generated_box`, `content_generates_box`),
`tests/suites/990-a-block-level-generated-box-is-in-the-elements-flow.cpp`

## Described in

CSS 2.1 §9.2.1 (a block-level box in normal flow), §9.2.2.1 (an atomic
inline-level box), §9.4.1 and §10.6.3 (the height of a block formatting
context); CSS Pseudo-Elements 4 §4.1;
`docs/phases/930-getcomputedstyle-answers-for-before-and-after.md`, §4;
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`

## Note

Phase 930 answered the box's own computed style and its used size, and
changed nothing in the layout; this phase is the layout's half. A generated
box is laid out as a box of its own from what its computed `display` says,
and a reader that wants its size can ask the box the layout keeps.
