# A generated box with no text that is floated or positioned has a box

**Phase 1129, [finding 1129](../findings/1129-a-generated-box-with-no-text-that-is-floated-or-positioned-had-no-box.md).**
Task: "A generated box with no text that is absolutely positioned or floated
has no box unless it is `display: block`"
([task](../tasks/1106-a-generated-box-with-no-text-that-is-positioned-or-floated-has-no-box.md)),
which the landing session of Phase 1106 found on 13 December 2026, on rows 3
and 6 of its page `gen` (pull request 1106, comment 7676098453). Measured
against Chromium 158.0.0, the install `make diff-selectors` uses
(`build/reference`), on 15 December 2026. Agent Whimbrel.

## What was wrong

`resolve_style` blockifies an element once its cascade is over: a box that is
out of flow or floated and whose `display` is `inline` or `inline-block`
computes to `block` (CSS 2.1 §9.7, §9.5.1; CSS Display 3 §2.7).
`resolve_pseudo_element` (`src/css/StyleResolver.cpp`) sets `display: inline`
on the style it starts from, runs `cascade_pseudo_element`, and returns what
the declarations left. A `::before` or `::after` with `position: absolute`,
`position: fixed` or `float` therefore stayed `inline`, and `generated_box`
(`src/layout/LayoutTree.cpp`) took its inline branch: an inline box with no
text in it is not generated outside a flex or grid container, so the box had
none at all, whatever its width, height, background or border. With text in
it the box was a run of its host's line, which a float or a positioned box is
not.

`getComputedStyle(el, '::before').display` already answered `block` for such a
box — `src/js/DomStyleBindings.cpp` reads the declarations itself — so the
answer a script got and the style the layout generated the box from
disagreed.

On `main` (`406260c6`) a host at (6, 6) that is `position: relative`, with
`.h::before { content: ""; position: absolute; left: 6px; top: 6px; width:
40px; height: 24px; background: rgb(255, 0, 0) }`, and the same with `float:
left` in place of the position, paint no box: `--dump-layout` shows the host
and no box inside it. With `display: block` beside the position or the float
the box is there, 40×24.

## What changed

One file. **`src/css/StyleResolver.cpp`**: `resolve_pseudo_element`
blockifies after the cascade, as `resolve_style` does. An out-of-flow or
floated box whose `display` is `inline` or `inline-block` computes to
`block`; every other `display` is left as the cascade left it. The
blockification is in `resolve_pseudo_element` and not in
`cascade_pseudo_element`, which `resolve_backdrop` shares.

`src/layout/LayoutTree.cpp` is unchanged. The style `generated_box` is given
is a block's, so it takes its block branch, which generates a box for an
empty `content` (`content_generates_box`), and puts the text in a text node
inside the box when there is any.

## Verification

`tests/suites/1129-a-generated-box-with-no-text-that-is-floated-or-positioned-has-a-box.cpp`
holds the generated box to Chromium's pixels, in one `TEST`. Each of its 37
pages holds one host, a 200×90 box at (6, 6) with seven words of transparent
text, and one generated box. On every page the head's picture is the
browser's pixel for pixel (a pixel differs when a channel differs by more
than 24); the suite fails on `main` at its first case. `main` differs from
the browser on 24 of the 37 pages:

| the generated box | the browser's red rectangle | `main`'s pixels that differ |
| :--- | :--- | ---: |
| `::before`, `position: absolute; left: 6px; top: 6px` | (12, 12) 40×24 | 960 |
| `::before`, `position: absolute; right: 6px; bottom: 6px` | (160, 66) 40×24 | 960 |
| `::before`, `position: absolute; left: 6px` | (12, 6) 40×24 | 960 |
| `::before`, `position: absolute; left: 6px; top: 6px; margin: 4px` | (16, 16) 40×24 | 960 |
| `::before`, `position: absolute; left: 10%; top: 10%; width: 20%; height: 20%` | (26, 15) 40×18 | 720 |
| `::before`, `position: fixed; left: 6px; top: 6px` | (6, 6) 40×24 | 960 |
| `::before`, `position: fixed; right: 6px; bottom: 6px` | (754, 570) 40×24 | 960 |
| `::before`, `float: left` | (6, 6) 40×24 | 960 |
| `::before`, `float: right` | (166, 6) 40×24 | 960 |
| `::before`, `float: left; margin: 4px` | (10, 10) 40×24 | 960 |
| `::before`, `float: left; clear: both` | (6, 6) 40×24 | 960 |
| `::before`, `float: left; width: 20%` | (6, 6) 40×24 | 960 |
| `::before`, `float: left`, in a host with no text | (6, 6) 40×24 | 960 |
| `::after`, `position: absolute; left: 6px; top: 6px` | (12, 12) 40×24 | 960 |
| `::after`, `position: absolute; right: 6px; top: 6px` | (160, 12) 40×24 | 960 |
| `::after`, `position: absolute; right: 6px; bottom: 6px` | (160, 66) 40×24 | 960 |
| `::after`, `float: left` | (6, 26) 40×24 | 960 |
| `::after`, `float: right` | (166, 26) 40×24 | 960 |
| `::after`, `float: left`, in a host with no text | (6, 6) 40×24 | 960 |
| `::before`, `display: inline-block; float: left` | (6, 6) 40×24 | 960 |
| `::before`, `content: "xxxx"; position: absolute; left: 6px; top: 6px` | (12, 12) 40×24 | 180 |
| `::before`, `content: "xxxx"; float: left` | (6, 6) 40×24 | 960 |
| `::after`, `content: "xxxx"; float: left` | (6, 26) 40×24 | 960 |
| `::before`, `float: left; padding: 2px; border: 2px solid` | (8, 8) 44×28, in a blue border | 1536 |

The 13 pages where `main` is right are the controls: a generated box with
`display: block` beside the position or the float; `display: inline-block`
with `position: absolute`, and in flow; a floated or positioned box in a flex
or grid host; a real element in the generated box's place; and the three
shapes that generate nothing (`content: normal`, `content: none`, and an
inline box with no text in it). An `::after` float stands on the host's
second line, at its top, and the host's second line of text begins to the
right of it, as it does beside a real float.

### The landing session's pages

The four pages of 80×60px cells, generated from comment 7676098453 on pull
request 1106 and measured as the landing session measures them, beside
`main`'s binary of `406260c6` and the browser:

| page | cells | the same on all three | mended | nearer | as far | farther | lost |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `gen` | 100 | 58 | 15 | 4 | 23 | 0 | 0 |
| `gen2` | 40 | 28 | 0 | 0 | 12 | 0 | 0 |
| `gen3` | 50 | 23 | 0 | 0 | 27 | 0 | 0 |
| `host` | 100 | 21 | 0 | 0 | 79 | 0 | 0 |

The 19 cells of `gen` that are mended or nearer are rows 3 and 6, the
`::after` that is absolutely positioned and the `::before` that floats, each
in ten kinds of background: all ten of row 3, and nine of row 6. The tenth,
`background: inherit`, is the same on all three, since the host's own picture
stands in the cell with or without the box. The 23 that are as far are
`main`'s own, and are as far on `main` alone.

### One shape that is farther from the browser than on `main`

An `::after` with `content: ""`, `position: absolute` and no offsets, in a
host that has text. The browser paints it after the last word of the host's
text; `main` paints no box, 960 pixels away; this branch paints the box at
the host's content origin, so 1,920 pixels differ — the box where the browser
has none, and none where the browser has it. That is where this engine puts
every absolutely positioned box with no offsets inside an inline formatting
context: a real `<i>` beside it is at the host's origin on `main` and here
alike (1,920 pixels on both), and a generated box with `display: block` was
there on `main` too. It is the third item of
[`docs/phases/774-an-absolutely-positioned-box-with-no-offsets-takes-its-static-position.md`](774-an-absolutely-positioned-box-with-no-offsets-takes-its-static-position.md)
under "What is still open", filed as
`docs/tasks/873-an-absolutely-positioned-box-among-text.md`. No code here
hides it.

### The gates

On the head this pull request ends on:

- `make -j2 test`: all 1022 engine test suites pass, with the cross-origin
  suite's 114 checks;
- `make reference-diff`: 35 pages, 308 boxes graded, 0 disagree;
- `make reftests`: 502 pairs, 363 agree and 139 disagree, and the ledger's
  139 are exactly those of this run;
- `make wpt`: 9570/9824 subtests in 190 files, 254 fail as listed, 0 fail and
  are not listed;
- `make diff-computed` 2646 graded answers, `make diff-declarations` 5937,
  `make diff-style-api` 4340, `make diff-rules` 7706: 0 disagreements each,
  and each ledger exact;
- `make diff-selectors`: 5542 questions, 0 disagree;
- `make render-conformance`: 77 of 78 render reftests and the one recorded
  failure, a second set of 41 of 41, 45016 of 45016 canvas checks;
- `make conformance` 1973/1973, `make js-conformance` 1154/1158,
  `make dom-conformance` 678/678, `make url-conformance` 1188/1188,
  `make xml-conformance` 1718/1718, `make diff-trees` 1500 of 1500 trees on
  each of its four sets, `make diff-xml` 4000 documents with 0 differing and
  3000 of 3000 round trips;
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base
  origin/main`, `make check-numbers` and `python3 tools/ci/check_rows.py`:
  0 failures each;
- `make -j2 asan-suite SUITE=tests/suites/1129-a-generated-box-with-no-text-that-is-floated-or-positioned-has-a-box.cpp`:
  the suite passes in the sanitizer build.

## What is still open

Two rows of `AGENTS.md` that were open before this phase, each with its file
in `docs/tasks/`:

- **An absolutely positioned box among text**
  (`873-an-absolutely-positioned-box-among-text.md`): the static position of
  an out-of-flow box inside a line, which Phase 774 left. An out-of-flow
  generated box with no offsets in a host that has text stands at the host's
  content origin, where the browser has it after the text; with `left` and
  `top` it is placed as the browser places it.
- **A float inside an inline box is not laid out**
  (`990-a-float-inside-an-inline-box-is-not-laid-out.md`): a floated
  generated box on a `span` is a block box inside an inline box, which this
  engine gives no size; a real float there is dropped the same way.

And what the task's own note named: a `display: table` generated box with no
text is a table box 40px wide and 0px high
(`990-a-table-box-takes-no-height.md`), which this phase does not touch.
