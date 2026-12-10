# Phase 990 — a block-level generated box is in its element's flow, and an inline-block one is an atomic inline

Task: "A block-level generated box is not counted in the element's height"
(`docs/tasks/930-a-block-level-generated-box-is-not-counted-in-the-elements-height.md`;
its row is struck in this pull request). Measured on 9 December 2026, and
again on 10 December after the landing session sent the pull request back.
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

### The second change, 10 December

The landing session sent the pull request back on 10 December 2026 at 00:28
UTC. On a page of its own of 2,100 cases — ten hosts, fourteen displays,
five boxes, before, after and both — `main` was as Chromium 158 in 939
cases and this branch in 1,629: 705 mended and 15 lost, in two kinds. Five
things were wrong, and each is wrong on plain elements as much as through a
generated box.

- **A generated box started from the element's whole style**, not from what
  inherits from it. `resolve_pseudo_element` was given `*style`, so the
  `::before` of `<div style="padding:3px;border:2px solid">` had the
  element's padding and border. An `inline-block` one with `content: ""`
  and `height: 10px` was `20px` high on a `16px/20px` line and made the
  element `34.46px` high where Chromium has `30px`; a block one with
  `content: "x"` and `height: 10px` was `40px` against `30px`. The box now
  starts from `pool.inherited_only(style, Display::Inline)` and the three
  inherited properties that function does not carry, and `inherit` still
  takes the element's value (CSS Pseudo-Elements 4 §2).
  `getComputedStyle(el, "::before")` already answered `0px` for that
  padding, and the layout now agrees with it.
- **A float that follows inline content was placed below the run.** CSS 2.1
  §9.5.1: "The top of a floated box is aligned with the top of the current
  line box". `layout_block` placed it at the bottom of the anonymous block
  the run is wrapped in, and the run was never laid out around it. In an
  `inline-block` host — where that anonymous block holds every line — the
  baseline of the host was then its bottom margin edge, as if it had no
  line: `30px` high against Chromium's `20px`, and `40px` with a text tail.
  The float now comes on the run's last line box when it fits there, after
  the line's content and the floats already on it, and the run is laid out
  again around the floats placed on it; when it does not fit, it is shifted
  down to the line box after the run, as it was. The baseline of an
  inline-block is the baseline of the last line box in the normal flow,
  wherever that line is — its own, or an anonymous block's — unless its
  `overflow` is not `visible`, which keeps the bottom margin edge (CSS 2.1
  §10.8.1).
- **A float's width was not counted in the width of the box that shrinks to
  fit around it.** With the float on the line, an `inline-block` or float
  host was as wide as its text alone, and the text lay over or under the
  float. A float is on the line box that is current when it comes, so it
  now counts in the min-content and the max-content width of that line
  (`min_content_width` and `max_content_width` in
  `src/layout/FloatTableLayout.cpp`): `<div style="display:inline-block">host<i style="float:left;width:40px;margin-left:7px"></i></div>`
  is `85.53px` wide with the text beside the float, as in Chromium, where it
  was `40px` wide.
- **An empty float was as wide as up to 120px of its containing block.**
  `<i style="float:left;height:10px"></i>` is `0px` wide in Chromium; here
  it took `min(available, 120px)`, which covered the line it was on. The
  shrink-to-fit clamp of `layout_float` no longer has that floor.
- **An automatic table stopped at its columns' min-content widths.** A
  table cell that held text and a generated `inline-block` was narrower
  than the cell's own line, which went to two lines: `50px` against `30px`
  in a padded cell. A table whose width is `auto` is now as wide as its
  columns' max-content widths when that fits in the containing block, and
  the room between minimum and maximum is shared out in proportion to the
  room each column has (CSS 2.1 §17.5.2.2).

On the landing session's page the branch is now as Chromium in 1,844 of the
2,100 cases and `main` in 939, and no case is lost: of the 8,400 lines
`main` differs from the browser in 3,360 and this branch in 431. A second
page of 1,530 cases, with the hosts that session asked for — a table cell, a
grid item, a floated host, a generated box with `position: relative`, and
the two at once — has `main` as Chromium in 327 and this branch in 730, and
no case lost. Three pages of plain floats, which hold no generated box, lose
no case either: a float between two runs of text in an inline-block, a float
and a block host (16 cases, `main` as Chromium in 2, this branch in 2); a
float before or after text in an inline-block and a float host of auto width
(12 cases, 0 and 9); and the same in blocks of a set width (10 cases, 0 and
0).

## 3. Verification

`tests/suites/990-a-block-level-generated-box-is-in-the-elements-flow.cpp`
holds 76 elements to Chromium 158: the element's rectangle against its
parent's and its computed height, the computed `display` and used `width`
and `height` of its `::before` and of its `::after`, and the element's
`textContent` and child count — 1064 answers, of which 53 boxes are
Chromium's whole row. The rows cover the block box before and after the
children, its height, margin, padding, border, width, percentage width and
height, `box-sizing`, auto margins, a negative margin, wrapping, `clear`,
`white-space: pre`, `text-align`, `text-indent`, a relative and an absolute
position, a float, an empty `content`, `attr()`, `display: none`, `contents`
and no `content` at all; `inline-block` with and without a size; `flex`,
`grid`, `table`, `list-item` and the table-internal displays; and the
parents that are inline, inline-block, flex, grid and `list-item`. The `v`
rows, added on 10 December, are the hosts the landing session asked for: a
generated box that floats in an `inline-block` host, a generated box in a
host that has padding and a border of its own, a table cell, a floated host
and a grid item.

Before the change the first probe page's 30 rows all differed from Chromium;
after it 20 do, and none for a reason of the generated box: the measure of
the text (`6.02051px` against `6.03125px`), and differences of the engine's
layout that plain elements show as well (§4).

The landing session's page of 2,100 cases and the page of 1,530 cases with
the hosts it asked for are in §2: no case is lost on either, where a case is
lost when `main` is as Chromium and this branch is not.

The suites of the phases behind the generated box pass unchanged — 930 (402
answers), 364, 385 and 799 — and `make test` is 944 suites with the
cross-origin suite's 114 checks, on the merge of `main` and on the head this
pull request ends on. On that head the gates that could see a layout change
are where `main` has them, one pair of reftests excepted:

- `make reference-diff`: 34 pages, 293 boxes graded, 0 disagree;
- `make reftests`: 502 pairs, 363 agree and 139 disagree, and the ledger's
  139 are exactly those of this run. `background-color-body-propagation-010`
  was among the ledger's 140 and is deleted from it: the `body::before` of
  that test has the body's `8px` margin no longer, and the page paints as
  its reference does;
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

Eleven things the probes of this phase found and it did not do, each a row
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
- **A word that does not fit beside a float stays on the float's line**
  (`990-a-word-that-does-not-fit-beside-a-float-stays-on-its-line.md`): in
  a `50px` box with a float `47px` wide before the word, the word is put at
  `left: 47px` and the box is `20px` high, where Chromium puts the word
  under the float and the box is `32px` high.
- **A float inside an inline box is not laid out**
  (`990-a-float-inside-an-inline-box-is-not-laid-out.md`): a float in a
  `span` has a rectangle of `0px` by `0px` where Chromium gives `20px` by
  `10px`, and a floated generated box in a `span` host is dropped.
- **The widest word is estimated at 0.55em a character, so a min-content
  width is narrower than the word**
  (`990-the-widest-word-is-estimated-at-0-55em-a-character.md`): a float
  or a table cell that cannot have its content width is `35.2px` wide where
  Chromium has `38.53px`.
- **A line box that holds an atomic inline is taller than Chromium's: the
  strut's descent is the font's own**
  (`990-a-line-box-with-a-tall-atomic-inline-is-taller-than-chromiums.md`):
  `24.46px` against `25px` for an empty inline-block `20px` high. The
  inline-block that holds a block-level box, which stood on its bottom
  margin edge, is done: it stands on the baseline of its last line, `20px`
  in both.
- **A table wraps a block-level child and its raw text in one anonymous
  cell** (`990-a-table-wraps-a-block-child-and-text-in-one-cell.md`):
  `16.5px` wide against `18.0625px`.
- **A table cell's 1px padding is answered by `getComputedStyle` and not
  laid out** (`990-a-table-cells-1px-padding-is-answered-and-not-laid-out.md`):
  a cell is `20px` high against `22px` while its computed padding is `1px`
  in both.

Each is wrong on plain elements as much as through a generated box: the
pages of the probes that hold no pseudo-element show the same numbers. The
measure of a letter is the font's own `6.02051px` against Chromium's
`6.03125px`, and is not a row.
