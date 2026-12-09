# Phase 990 — a block-level generated box is in its element's flow, and an inline-block one is an atomic inline

Task: "A block-level generated box is not counted in the element's height"
(`docs/tasks/930-a-block-level-generated-box-is-not-counted-in-the-elements-height.md`;
its row is struck in this pull request). Measured on 9 December 2026.
Finding 990; agent Whimbrel.

## 1. What was wrong

Phase 215 made a `::before` or `::after` with a string `content` an inline
run: a `TextBox` with no node, appended before the element's children or
after them. `generated_run` in `src/layout/LayoutTree.cpp` laid the box's
`content` out as that text box whatever the box's computed `display` said.
A block-level generated box was therefore not a block-level box: it shared
the element's line, and the element's height did not count it.

On the merge base `a7a3bcee`, in a block 300px wide with
`font: 10px/12px monospace`, `<div id=e>one</div>` measured against
Chromium 158.0.8127.0:

| on the box | Chromium | here |
| :--- | :--- | :--- |
| `#e::before { content: "x"; display: block }` | `24px` | `12px` |
| the same on `::after` | `24px` | `12px` |
| `display: block; height: 30px` | `42px` | `12px` |
| `display: block; margin: 5px` | `29px` | `12px` |
| `display: inline-block` | `12px` | `21.7119px` |

Both `getComputedStyle(el).height` and `getBoundingClientRect().height` read
it. An `inline-block` box was not an atomic inline either: the text box in
the line made the element `21.7119px` high where Chromium gives `12px`. An
inline box, a float and an absolutely positioned box kept the element's
height as both have it; only the measure of the text differed.

## 2. What changed

`generated_run` is `generated_box`, in `src/layout/LayoutTree.cpp`. Nothing
else in the tree is touched.

- **The computed `display` decides the box.** The style still comes from
  `resolve_pseudo_element(element, which, *style)` and the text from
  `evaluate_content` with the counters in scope, and `display: none` and
  `display: contents` still generate nothing. An `inline` box is the text
  box of Phase 215, as it was. Any other box is a box of its own, with no
  node, made by the choice `build_boxes` makes for an element: a table, a
  table row, a table cell, a flex container, a grid container, else a block
  box — which is what `block`, `inline-block`, `list-item`, `table-caption`,
  `table-row-group`, `table-column` and `table-column-group` get.
- **The text is a text node of the box.** Its style is
  `pool.inherited_only(box_style, Display::Inline)` and its white space
  follows the text-node path of `build_boxes`: `preserves_spaces()` keeps
  every space, `preserves_newlines()` keeps a newline, else
  `collapse_whitespace`. `drop_collapsible_whitespace` and
  `normalize_table_children` then run over the box, as they do over an
  element's children. `content: "a\A b"; white-space: pre` is two lines, and
  `content: " "` is an empty block.
- **An empty `content` is a box with no text in it.** A new file-local
  `content_generates_box` says whether a non-inline `content` generates a
  box: `normal`, `none`, `inherit`, `initial` and `unset` do not, and a
  value made only of the items Phase 364 ignores (`url()`, a function it
  does not know) does not; a string, `attr()`, `counter()`, `counters()` and
  the four quote keywords do, even when the text they make is empty — which
  is what a clearfix `::after` and a spacer with a height are. A `var()` is
  left to the text the cascade resolved for it.

The order in the flow is the one Phase 215 gave: the `::before` box before
the element's children, the `::after` box after them. It can be read now. A
block `::before` with `clear: both` that precedes a float needs no clearance
(the element is `24px` high); a block `::after` with `clear: both` that
follows one is moved below it (`50px`). Nothing is inserted into the
document: `textContent` and the child count are what the page made them.

## 3. Verification

`tests/suites/990-a-block-level-generated-box-is-in-the-elements-flow.cpp`
holds 61 elements to Chromium 158: the element's rectangle against its
parent's and its computed height, the computed `display` and used `width`
and `height` of its `::before` and of its `::after`, and the element's
`textContent` and child count — 854 answers, of which 47 boxes are
Chromium's whole row. The rows cover the block box before and after the
children, its height, margin, padding, border, width, percentage width and
height, `box-sizing`, auto margins, a negative margin, wrapping, `clear`,
`white-space: pre`, `text-align`, `text-indent`, a relative and an absolute
position, a float, an empty `content`, `attr()`, `display: none`, `contents`
and no `content` at all; `inline-block` with and without a size; `flex`,
`grid`, `table`, `list-item` and the table-internal displays; and the
parents that are inline, inline-block, flex, grid and `list-item`.

Before the change the first probe page's 30 rows all differed from Chromium;
after it 20 do, and none for a reason of the generated box: the measure of
the text (`6.02051px` against `6.03125px`), and differences of the engine's
layout that plain elements show as well (§4).

The suites of the phases behind the generated box pass unchanged — 930 (402
answers), 364, 385 and 799 — and `make test` is 930 suites with the
cross-origin suite's 114 checks. On the head `89c3dab9b` the gates that
could see a layout change are where `main` has them:

- `make reference-diff`: 34 pages, 293 boxes graded, 0 disagree;
- `make reftests`: 502 pairs, 362 agree and 140 disagree, and the ledger's
  140 are exactly those of this run;
- `make wpt`: 9570/9824 subtests in 190 files, 0 fail and are not listed;
- `make diff-computed` 2646 graded answers with 13 disagreements,
  `make diff-declarations` 5937 with 7, `make diff-style-api` 4340 with 7,
  `make diff-rules` 7706 with 0 — each ledger exact;
- `make diff-selectors`: 5542 questions, 0 disagree;
- `make render-conformance`: 77 of 78 render reftests and the one recorded
  failure, a second set of 41 of 41, 45016 of 45016 canvas checks;
- `make -j1 asan-suite SUITE=tests/suites/990-a-block-level-generated-box-is-in-the-elements-flow.cpp`:
  the suite passes in the sanitizer build.

The gates that cannot see a layout change are where `main` has them as
well: `make conformance` 1973/1973, `make js-conformance` 1154/1158,
`make dom-conformance` 678/678, `make url-conformance` 1188/1188,
`make xml-conformance` 1718/1718, and `make diff-trees` 1500 of 1500 trees
on each of its four sets. `make diff-xml` wants an `lxml` this sandbox has
not, and `make fuzz` was not run.

A rendered page shows the box painted as a box: the background and border of
a block `::before`, its text in its own line, and an `inline-block` `::after`
beside the element's text.

## 4. What is still open

Seven things the probes of this phase found and it did not do, each a row
under the task's in `AGENTS.md`, with a file in `docs/tasks/`:

- **An inline generated box collapses the text that `white-space: pre`
  keeps** (`990-an-inline-generated-box-collapses-white-space-pre-text.md`):
  `content: "a\A b"; white-space: pre` on an inline box is `12px` high here
  and `24px` in Chromium. The inline branch was left as Phase 215 wrote it.
- **A generated box's used size is not answered for `counter()`,
  `counters()`, `open-quote` or `var()` content, nor for `pre-line` text**
  (`990-a-generated-boxs-used-size-is-not-answered-for-counter-content.md`):
  the reader answers `auto`, or one line for two.
- **A block box that holds inline content takes no `min-height`,
  `max-height` or `box-sizing: border-box` height**
  (`990-a-block-box-of-inline-content-takes-no-min-or-max-height.md`):
  `min-height: 20px` on such a box is `24px` against `32px`, a
  `border-box` height of `30px` with `padding: 5px` is `40px` against `30px`.
- **A flex or grid container lays its raw text out at `line-height: normal`**
  (`990-a-flex-or-grid-container-lays-raw-text-out-at-line-height-normal.md`):
  `12.5px` against `12px`, and `12.5px` against `30px` under
  `line-height: 30px`.
- **An inline box's rectangle is as tall as its line-height, where Chromium
  158 gives the font's own height**
  (`990-an-inline-boxs-rectangle-is-a-line-height-tall.md`): `12px` against
  `11px`, `30px` against `11px` under `line-height: 30px`.
- **An inline-block that holds a block-level box stands on its bottom margin
  edge, not on the baseline of its last line**
  (`990-an-inline-block-that-holds-a-block-stands-on-its-bottom-edge.md`):
  the line box is `26.288px` against `24px`.
- **A table wraps a block-level child and its raw text in one anonymous
  cell** (`990-a-table-wraps-a-block-child-and-text-in-one-cell.md`):
  `16.5px` wide against `18.0625px`.

Each is wrong on plain elements as much as through a generated box: the
pages of the probes that hold no pseudo-element show the same numbers. With
them, and not a row of its own, the strut of a line box takes the font's own
descent — `2.2881px` where Chromium has `3px`, which an empty inline-block
`20px` high on the baseline shows as `22.288px` against `23px` — as the
measure of a letter is the font's own `6.02051px` against Chromium's
`6.03125px`.
