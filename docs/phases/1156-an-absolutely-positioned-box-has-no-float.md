# An absolutely positioned box has no float

**Phase 1156, [finding 1156](../findings/1156-an-absolutely-positioned-box-kept-its-float.md).**
Task: "An absolutely positioned box keeps its float"
([task](../tasks/1151-an-absolutely-positioned-box-keeps-its-float.md)), which the
landing session found on 16 December 2026 on the page that tried #1129 (a
generated box with no text that is floated or positioned has a box;
Whimbrel). Measured against Chromium 158.0.0, the install
`make diff-selectors` uses (`build/reference`), on 16 December 2026. Agent
Whimbrel.

## What was wrong

CSS 2.1 §9.7: "if 'position' has the value 'absolute' or 'fixed', the box is
absolutely positioned, the computed value of 'float' is 'none'". `main`
(`97d3ec4`) kept the float in three places, and left out one thing the rule
implies:

- **the cascade.** `resolve_style` and `resolve_pseudo_element`
  (`src/css/StyleResolver.cpp`) blockify an out-of-flow box once its cascade
  is over and left `float_type` as the declarations had it.
- **the read path.** `computed_longhand` (`src/js/DomStyleBindings.cpp`)
  answers `float` from the declarations, so `getComputedStyle(el).float` and
  `.cssFloat` answered `left` for an absolutely positioned element and for
  its `::before`.
- **the layout.** The inline formatting context places every floated child
  first and makes a float band of it (`src/layout/LayoutBox.cpp`, "2b. Floats
  that share this formatting context"), and it asked `is_floated()` alone. An
  out-of-flow box that declared a float was laid out as a float as well, so
  the text beside it moved over.
- **the floats inside the box.** `establishes_bfc`
  (`src/layout/FloatTableLayout.cpp`) gave an out-of-flow box a block
  formatting context only when it was floated too, so an absolutely
  positioned box did not hold the floats inside it.

The task's page, a 40×30 box at (300, 40) with `position: absolute; float:
left` before the word:

| asked | Chromium 158 | `main` | here |
| :--- | :--- | :--- | :--- |
| a `<span>`: the left of the word; its computed `float` | 0; `none` | 40; `left` | 0; `none` |
| a `::before` with `content: "x"`: the same | 0; `none` | 40; `left` | 0; `none` |
| a `::before` with `content: ""` and `display: block`: the same | 0; `none` | 40; `left` | 0; `none` |
| a `::before` with `content: ""`: the same | 0; `none` | 40; `left` | 0; `none` |

And a 200px-wide box that holds a 40×30 float (the page `hgt`, 12 lines):

| the box | Chromium 158: its height | `main` | here |
| :--- | ---: | ---: | ---: |
| `position: absolute` | 30 | 0 | 30 |
| `position: absolute; float: left` | 30 | 30 | 30 |
| `position: fixed` | 30 | 0 | 30 |
| `position: fixed; float: right` | 30 | 30 | 30 |
| `position: absolute`, a word after the float | 30 | 20 | 30 |
| `position: absolute`, a right float | 30 | 0 | 30 |
| `position: absolute; height: 10px` | 10 | 10 | 10 |
| `position: absolute; float: left; height: 10px` | 10 | 30 | 10 |
| `position: absolute; float: left; overflow: hidden` | 30 | 30 | 30 |
| `position: relative` | 0 | 0 | 0 |
| in flow | 0 | 0 | 0 |
| `display: inline-block` | 30 | 30 | 30 |

## What changed

Four files.

- **`src/css/StyleResolver.cpp`**: after the blockification of
  `resolve_pseudo_element` and of `resolve_style`, an out-of-flow box gets
  `float_type = FloatType::None`.
- **`src/js/DomStyleBindings.cpp`**: `computed_longhand` answers `none` for
  `float` when the computed `position` is `absolute` or `fixed`. The
  `display` branch asks `float` through `computed_value` and blockifies on
  `out_of_flow` already, so `display` answers as it did.
- **`src/layout/FloatTableLayout.cpp`**: `establishes_bfc` is true for an
  out-of-flow box, whatever its computed `float` (CSS 2.1 §9.4.1).
- **`src/layout/LayoutBox.cpp`**: a block formatting context grows to its
  lowest float, and an out-of-flow box with a height of its own is left with
  that height (CSS 2.1 §10.6.4).

`layout_float`, `is_floated` and the passes over floats are unchanged: an
out-of-flow box is not floated any more, so they pass it by.

## Verification

`tests/suites/1156-an-absolutely-positioned-box-has-no-float.cpp`, one `TEST`
in four blocks: what the read path answers for 15 elements and 10 generated
boxes, where the word beside the box begins in 18 hosts, the height of 11
boxes that hold a float, and six painted pages. The suite passes on the head
and fails on `main` at its first assertion (`read(r.id) == r.expected`, line
112):

    make -j2 suite SUITE=tests/suites/1156-an-absolutely-positioned-box-has-no-float.cpp
    one_suite: 1 suite(s) passed, each alone: an_absolutely_positioned_box_has_no_float

The landing session's pages for #1129 (`ec`, `gb`, `gp`; their generator is
comment 7759159437 on pull request 1129) and two pages of this phase's own
(`pr`, 59 cases, and `hgt`; their sources are in the note on pull request
1156 that gives the counts), beside `main`'s binary of `97d3ec4` and the
browser:

| page | lines | wrong on `main` | wrong here | mended | lost |
| :--- | ---: | ---: | ---: | ---: | ---: |
| `ec` | 5 | 5 | 0 | 5 | 0 |
| `gb` | 6,913 | 1,190 | 1,190 | 0 | 0 |
| `gp` | 15,361 | 6,280 | 6,200 | 80 | 0 |
| `pr` | 119 | 71 | 12 | 59 | 0 |
| `hgt` | 12 | 5 | 0 | 5 | 0 |

The 80 lines of `gp` are "the word: left and top" beside a `::before` or
`::after` with `position: absolute; float: left`, in a block, a list item, a
table cell and an inline-block: 10 for each of the eight pairs of host and
pseudo-element, five `display` values and two `content` values each. `main`
has 40 there, the browser 0.

The 12 lines of `pr` that are still wrong are `main`'s own, and two of them
by a hundredth of a pixel:

- seven are the static position of an out-of-flow box with no offsets: after
  text, beside a float, and for `position: fixed`; the box stands at the
  origin of its containing block where the browser has it in the line
  ([task 873](../tasks/873-an-absolutely-positioned-box-among-text.md));
- one is a `position: relative` float, which `left` and `top` do not move
  ([task 1156](../tasks/1156-a-relative-floated-or-inline-box-is-not-moved-by-left-and-top.md));
- two are the rectangle of an inline element that is a flex or grid item,
  which is empty here
  ([task 980](../tasks/980-an-inline-element-that-is-a-flex-item-has-no-rectangle.md));
- two are a text width: 337.15 where the browser has 337.16, and 28.9 where
  it has 28.91.

### The gates

On the head this pull request ends on:

- `make -j2 test`: all 1043 engine test suites pass, with the cross-origin
  suite's 114 checks;
- `make reference-diff`: 35 pages, 308 boxes graded, 0 disagree;
- `make reftests`: 502 pairs, 364 agree and 138 disagree, and the ledger's
  138 are exactly those of this run;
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
- `make -j2 asan-suite SUITE=tests/suites/1156-an-absolutely-positioned-box-has-no-float.cpp`:
  the suite passes in the sanitizer build;
- `make fuzz`: its seven parts, 0 findings each: 400 parser mutations, 400
  pipeline runs, 600 mutations of 3,074 XML documents, 2,400 media cases,
  5,009 colour inputs, 2,000 Brotli mutations, and 57 curated and 150 mutated
  network cases.

## What is still open

Nothing of this task's. What the probes found beside it is `main`'s own, and
stands in rows of `AGENTS.md`:

- **An absolutely positioned box among text**
  ([task 873](../tasks/873-an-absolutely-positioned-box-among-text.md)): the
  static position of an out-of-flow box with no offsets.
- **An inline element that is a flex item has no rectangle**
  ([task 980](../tasks/980-an-inline-element-that-is-a-flex-item-has-no-rectangle.md)):
  its row says a grid item was not asked; the `pr` page asks one, and its
  rectangle is empty as a flex item's is.
- **A `position: relative` floated or inline box is not moved by `left` and
  `top`**
  ([task 1156](../tasks/1156-a-relative-floated-or-inline-box-is-not-moved-by-left-and-top.md)),
  a new row.
- **A float, a box with `overflow` other than `visible` and an inline-block
  grow to their lowest float although they have a height of their own**
  ([task 1156](../tasks/1156-a-box-with-a-height-of-its-own-grows-to-its-lowest-float.md)),
  a new row: this phase's line in `LayoutBox.cpp` leaves them as `main` has
  them.
