# Phase 930 — `getComputedStyle(el, "::before")` answers the computed style of the generated box

Task: "`getComputedStyle` does not answer for `::before` or `::after`"
(`docs/tasks/799-getcomputedstyle-does-not-answer-for-before-or-after.md`;
its row is struck in this pull request). Measured on 8 December 2026.
Finding 930; agent Whimbrel.

## 1. What was wrong

`getComputedStyle` has taken a second argument since Phase 776, and read
`::backdrop` with it. Every other name was answered with the element's own
block: `computed_style` passed an empty pseudo-element to `compute_block`, and
the reader had no way to tell a generated box from the element. With the task's
page — `:is(#x)::before{content:"x";color:rgb(1,1,1)}` and
`#x{color:rgb(4,4,4)}` on `<p id=x class="a b">` — the engine answered
`rgb(4, 4, 4)` for the pseudo-element's `color` and `normal` for its `content`,
where Chromium 158.0.8127.0 and jsdom 31.0.0 both answer `rgb(1, 1, 1)` and
`"x"`.

The layout had the box's style — Phase 215 generates the boxes, Phase 799
orders their rules by the specificity of their `:is()` and `:not()` arguments —
and no script could read it. `StyleResolver::resolve_pseudo_element` is what
the layout asks; `getComputedStyle` is what a script asks. Three things kept
them apart, all in the computed reader (`src/js/DomStyleBindings.cpp`):

- **No rule could be found.** The reader parses a sheet with the script
  matcher, and that matcher recorded one pseudo-element, `backdrop` (Phase
  776). A compound that names `::before` was a pseudo-class that matches
  nothing, so `matching_specificity_for_pseudo(element, "before")` found no
  rule at all: the first fix, which made the reader compute a block for
  `::before`, left every property of it at its initial value.
- **A pseudo-element had no parent.** `Block` had one flag for one,
  `orphan`: nothing to inherit from, which is right for `::backdrop` (the
  Fullscreen definition) and wrong for a generated box, whose parent is its
  originating element (CSS Pseudo-Elements 4 §4.1).
- **Every walk to a parent started in the wrong place.** The inherited value
  in `computed_longhand`, the `font-size` chain, the `font-weight` walk,
  `currentcolor` in `resolved` and `decoration_color_is_currentcolor` each
  walk up the tree with a block; none could start at the element with the
  box's block in hand.

The first head of this pull request was sent back for a second answer, which
`main` had right by accident: `width` and `height`. CSSOM's resolved value is
the used size of a box that is laid out, and with that head the reader
answered the computed value; `main` answered for the element, and an element
is as wide as its block-level generated box. §2 says what was done about it.

## 2. What changed

- **`src/js/DomWindowBindings.cpp`** — the second argument names `before` or
  `after` for `::before`, `:before`, `::after` and `:after`, ASCII
  case-insensitively, beside `::backdrop`. What is not one of those names is
  the element's own style, as it was.

- **`src/js/DomStyleBindings.cpp`**
  - `Block::generated` joins `Block::orphan`. `compute_block` sets it for
    `before` and `after`; `orphan` is now for the other pseudo-elements the
    reader computes, `::backdrop`.
  - The inherited value: `computed_longhand`'s walk up the tree starts at the
    element itself for a generated box, which is asked for its own block.
  - `font_size_px` and `font_weight_of` take what one block says as a link of
    the chain (a lambda returning whether the chain ends there), so that a
    generated box's own block is the first link and the originating element's
    block the second; `all: revert` on the box asks the user-agent sheet for
    the element, as it does on the element.
  - `currentcolor` in `resolved`, and `text-decoration-color`, resolve against
    the originating element's own colour for a generated box.
  - `content: normal` computes to `none` on a generated box (CSS Generated
    Content 3 §1), and a box with no content has no size of its own.
  - The element's `style` attribute is not the box's — no inline declarations
    are collected for a pseudo-element — and what it sets that is inherited is
    inherited.
  - **The used size of a box that is laid out.** `used_content_size` answers a
    generated box with `generated_used_size`: the size CSSOM asks for — what
    `width` and `height` size, in pixels — worked out from the box's own
    computed style and the containing block the originating element's layout
    box gives. In flow that is the element's content box, and the nearest
    block container above it when the element has none (an inline element, a
    `display: contents` one); out of flow it is the padding box of the nearest
    positioned ancestor, and the viewport for a fixed box and for an ancestor
    chain with no box. CSS 2.1 §10.3 and §10.6 are the arithmetic, with §8.3
    for the edges, §10.3.5 for a float and an inline-block and §10.6.4 for a
    percentage height that has no basis. `em`, `rem`, `ch`, `ex` and the
    viewport units are the box's own; `fit-content`, `max-content` and
    `min-content` (CSS Sizing 3 §2.1) and `min()`, `max()` and `clamp()` are
    read against the text the box holds. An item that stretches fills its area
    (CSS Box Alignment 3 §5.3), and a flex item is as wide as its `flex-basis`
    lets it be. A box that is not laid out — under `display: none`, in the
    head — and a box whose size is the layout's to decide keep their computed
    value, which is also all an inline box has (CSS 2.1 §10.3.1).
  - **What generates no box.** A replaced element and a form control that
    draws itself have no `::before` or `::after` box (CSS Pseudo-Elements 4
    §4.1): `img`, `canvas`, `video`, `audio`, `iframe`, `object`, `embed`,
    `textarea`, `select`, `option`, `optgroup`, `col`, `colgroup` and an
    `input` that is not a checkbox or a radio button. Their answer is the
    computed value, as it is for `content: none` and `display: none`.
  - **A box that is an item is blockified.** The box is a child of its
    originating element, so it is a flex or grid item when that element is a
    flex or grid container, and an item's computed `display` is blockified
    (CSS Display 3 §2.7) as a float's and an out-of-flow box's already were
    (finding 940): `inline` reads `block`, `inline-flex` reads `flex`, and a
    table-internal box, which cannot be an item outside a table, reads
    `block`. An element that is an item is not blockified yet, and this phase
    left that alone.

- **`src/dom/Selector.cpp`, `include/litebird/dom/Selector.hpp`** —
  `parse_pseudo` records `before` and `after`, with their legacy one-colon
  spellings, as the pseudo-element of the compound, as it has recorded
  `backdrop` since Phase 776. A compound that named `::before` had been a
  pseudo-class that matches nothing, so a selector could go on after it and
  `:not()` and `:has()` could take it. Now nothing may follow a pseudo-element,
  and `parse_list` takes a flag that lets `:is()`, `:where()` and `:matches()`
  hold one and no other functional pseudo-class. `querySelectorAll(s).length`
  on `<p id=x class=a>t<span>s</span></p><dialog>d</dialog>`, `main` being the
  four engine files as `main` `5b54aed3` has them. Nothing `main` has merged
  since changes the four: not #950 (`24e9063c`), which `1d12453c` carries, and
  not #946, #948, #953 and #954 (`5ada25f3`), which it does not:

  | selector | `main` | now | Chromium 158 | jsdom 31 |
  |---|---|---|---|---|
  | `p::before` | 0 | 0 | 0 | 0 |
  | `:is(::before)`, `:where(p::before)`, `p:is(::before)`, `:is(p::before, p)` | 0, 0, 0, 1 | 0, 0, 0, 1 | 0, 0, 0, 1 | 0, 0, 0, 1 |
  | `p:not(::before)`, `p:has(::before)`, `:not(p::before)`, `p:not(:before)` | 1, 0, 7, 1 | `SyntaxError` | `SyntaxError` | `SyntaxError` |
  | `p::before span`, `p::before > span`, `p::before.x`, `p::before::after`, `p:before span` | 0 | `SyntaxError` | `SyntaxError` | `SyntaxError` |
  | `p::before:hover` | 0 | `SyntaxError` | `SyntaxError` | 0 |

  `:is()` and `:where()` answered what the references answer before this
  phase, because a `::before` that is a pseudo-class matches nothing; the
  reader needed the name recorded, and the matcher took the rest with it.
  `p::before:hover` is the one selector of the table the references differ on:
  Selectors 4 §3.6.3 lets a user-action pseudo-class follow a pseudo-element,
  jsdom takes it and matches nothing, Chromium throws, and the engine throws
  as Chromium does. `insertRule` is stricter than `querySelectorAll` in all
  three: `:is(::before)`, `:where(p::before)`, `:is(::backdrop)`,
  `:where(::backdrop)`, `:not(::before)`, `:not(::backdrop)`,
  `p::before span`, `p::before:hover`, `:is(::first-line)` and
  `p:first-line span` throw a `SyntaxError` in the engine and in both
  references.

  `::backdrop` is as Phase 776 left it: nothing may follow it, and it is not a
  selector inside `:is()` or `:where()` either, which both references accept
  and match nothing with. That is left to the row this phase adds.

- **`tests/suites/776-backdrop-is-author-addressable.cpp`** — one assertion
  changed. It held that `::before span` parses; a `::before` is a
  pseudo-element to the matcher now, so nothing may follow it and both
  references throw a `SyntaxError` at it.

`tests/suites/930-getcomputedstyle-answers-for-before-and-after.cpp` is the
suite: the task's page; what the box inherits and what it does not; what its
cascade takes; the state of the originating element; `content`; the forms of
the second argument; changes between two reads; at-rules; custom properties;
the selectors that name a generated pseudo-element; 24 rules whose winner is
read twice, by `getComputedStyle` and by `resolve_pseudo_element`; the task's
page through `::after`; and, in four parts, a laid-out box: its size as a
block, a float, an absolute box, a percentage, a `calc()` and wrapping text;
as a flex or grid item, with `min()`, `max()` and `clamp()`, and on the
elements that generate no box and the boxes that are not laid out; its lengths
in `em` and `rem`; and the `display` it is blockified to.

## 3. Verification

- `make -j2 all`: exit 0.
- `make -j2 suite SUITE=tests/suites/930-getcomputedstyle-answers-for-before-and-after.cpp`:
  PASSED, exit 0, and it prints
  `[930] 402 answers on the generated boxes, 24 of them rules read by getComputedStyle and by the layout, agree with Chromium 158 and jsdom 31, and 165 of a laid-out box with Chromium alone`.
  `make -j2 suite SUITE=tests/suites/776-backdrop-is-author-addressable.cpp`:
  PASSED, exit 0.
- The suite was made to fail first. With the four engine files taken back to
  `main`'s own (`5b54aed3`, the second parent of the merge it was run on) and
  the engine rebuilt, it fails with 132 wrong answers, the first of them
  `task: ::before color: got rgb(4, 4, 4), want rgb(1, 1, 1)`; with the files
  back it passes again. That build is also where `main`'s answers in the table
  of §2 were read. That was the suite's first twelve parts, which were all it
  had then. Parts 13 to 16 are of a laid-out box, and `main` answers such a
  read with the element's own style: the same number where the box is a block
  as wide as its element, and another one where it is not.
- The suite's expectations are the two references' answers, read on the
  suite's own pages with the two installs `make diff-selectors` uses
  (`build/jsdom` 31.0.0, `build/reference` Chromium 158.0.8127.0): 207
  questions on 13 pages, both references give the same answer to 204, and for
  all 204 the suite expects it and the engine gives it. The three others are
  named in the suite: the `@container` rule of part 8, which jsdom does not
  evaluate; `before` with no colon, which Chromium takes for the box; and the
  prototype of the returned `CSSStyleDeclaration`, which jsdom does not give.
- The wider reading, on the tree of `3b6e1d5` with this phase's change: of 925
  answers on which the two references agree (`length`, `item(0)` and `cssText`
  aside), the engine gave 863. The 62 it did not, by the probe's own cases:
  32 the second argument's other forms, 8 the forms of a `content` value, 8
  more `content` answers, 5 `container-name`, `container-type` and the
  logical insets, 5 custom properties, 2 `styleElement.disabled = true`, and 1
  each on the `display` and `inline` pages. `main` has since merged #917
  (logical insets) and #940 (blockification), which answer two of those
  causes as the references do.
- On `1d12453c` (`main` `24e9063c` in it), six pages of the same kind: 294
  answers, the references agree on 273, the engine gives 215 of those. The 58:
  27 are the second argument's other forms (below),
  8 are `content` values (`'y'` is not `"y"`, `attr(data-x)` is not `"hello"`,
  `var(--v)` is not `"z"`, `"\201C"` is not `"“"`, `5` and
  `url("x.png") alt` are not `none`, a gradient keeps its colour names), 4 are
  `container-name` and `container-type`, which read `""` where both
  references read `none` and `normal`, on the element as on the box, and 19
  are what the two selector parsers answer for the other pseudo-elements and
  for `::backdrop` inside `:is()` or `:where()` (the row this phase adds). The
  logical insets (8 answers), the blockified `display` (14) and the box of an
  element that generates none (16) agree throughout.
- A box is answered for an element that generates none, as both references
  answer: on `<p id=n style="display:none">`, an `img`, an `input` and a `br`,
  each with a rule `content:"x";color:rgb(1,1,1)` for its `::before` and
  `display:block` on the first, the box's `display`, `content` and `color` are
  `block`, `"x"`, `rgb(1, 1, 1)` for the first and `inline`, `"x"`,
  `rgb(1, 1, 1)` for the other three, in the engine and in both references.
- **The used size, which the landing session sent back.** The first head of
  this pull request (`24eb777b`) was made a draft on 8 December at 16:46 UTC:
  with it the `width` and `height` of every generated box read the computed
  value — `auto`, or the percentage as written — where Chromium 158 gives the
  used size, 18 of 34 answers on a page of seventeen such boxes, and `main`
  gave the element's own size, right for no good reason. What mends it is
  `generated_used_size` (§2). The eleven boxes the landing session named are
  read again on a page of the same kind — a block 300px wide, `font:
  10px/12px monospace` — with 29 more: a clearfix, blocks, a list item, a
  percentage height, an overlay with four insets, absolute boxes, floats, a
  grid container, percentages, a `calc()`, a `max-width`, wrapping text, an
  inline box, `width: 40px; height: 8px`, margins, paddings and borders. Of
  180 answers (the `::before` and the `::after` of 30 elements: two sizes and
  two displays each) 8 differ, and all 8 are the engine's measure of the text,
  `6.02051px` for Chromium's `6.03125px` and `12.041px` for `12.0469px`, which
  an ordinary element reads the same way.
- **The boxes beyond that page**, on pages of the same kind: 145 rows and 495
  answers, of which 49 rows differ (65 answers), and none of them a size the
  reader could reach.
  - 43 boxes that are flex or grid items, with `min()`, `max()` and
    `clamp()`, the replaced elements and form controls that generate no box,
    `display: none`, a `<details>` that is not open, a table column, an empty
    box: 9 rows differ. Four are the text's measure; the others are a flex
    item that grows (`293.969px` against `auto`), a vertical writing mode, an
    empty box that stretches in a container with no height (`12px` against
    `0px`), and a box under `display: contents`, whose containing block is the
    viewport — 1024 by 768 in the browser and 800 by 600 in the engine's
    harness, as it is for an ordinary element.
  - 30 boxes whose lengths are in `em`, `rem`, `ch`, `ex`, `lh`, `cap` and
    `ic`, in widths, heights, margins, paddings, borders, insets and
    `max-width`: 5 differ — `ch` and `ex`, which the engine's cascade takes
    for half the font size as it does for every element, and the three units
    it does not know.
  - 30 boxes of the kind the landing session named — a clearfix, blocks, a
    list item, percentage heights, overlays with insets, absolute boxes,
    floats, a grid container, percentages, a `calc()`, a `max-width`, wrapping
    text, an inline box, an inline-block, a table, a flex box, margins,
    paddings and borders: 6 rows differ, and all 6 are the text's measure,
    `6.03125px` against `6.02051px` and `12.0469px` against `12.041px`.
  - 42 boxes whose `display` is blockified, as items of a flex or a grid
    container, floats and out-of-flow boxes, with 6 elements in the same
    containers: 36 boxes and 6 elements. Every box's `display` agrees, and 22
    of the 36 differ in the text's measure only; the 6 elements do not agree,
    an element that is an item not being blockified by the engine (§4); and a
    `ruby` box in a grid container reads `ruby` and `auto` by `auto` where
    Chromium reads `block ruby` and `300px` by `12px`.
- **The box's other used lengths, and the element's**, measured on this head
  at 20:01 UTC, after the landing session named five of them at 19:56 UTC as
  wrong on `main` too: 20 boxes, 18 lengths of each, and 8 elements, 16 of
  each. Every box and every element differs. `min-width` and `min-height` are
  `0px` in Chromium and `auto` here; an `auto` margin is `100px` on both sides
  of a block box, `180px` beside a `margin-right: 20px`, and `100px` on both
  sides of an absolutely positioned box, where the engine reads `auto`; the
  insets of an absolutely positioned box are the used offsets in Chromium and
  `auto` or the percentage as written here; and the `right` and `bottom` of a
  relatively positioned box are `-10px` and `-5px` in Chromium for
  `left: 10px; top: 5px`, where the engine reads `auto`. The percentages of
  `margin` and `padding` are the used values on a box since this phase, and
  are still as written on an element (`10%` for `30px`). These are the
  element's own answers as much as the box's; §4.

- The gates, each exiting 0 on the head this pull request ends on, a merge
  of `main` `13f5445c`, 20:38–20:47 UTC, after `make -j2 all` exit 0: `make
  test` — all 919 engine test suites, and the cross-origin suite's 114 checks
  with 0 failures; `make
  conformance` — DOM tree construction 1973/1973; `make js-conformance` —
  1154/1158, 0 crashes and 0 timeouts; `make dom-conformance` — 678/678; `make
  url-conformance` — 1188/1188; `make xml-conformance` — 1718/1718; `make wpt`
  — 9570/9824 subtests in 190 files, 254 failing as listed; `make diff-trees`
  — 1500/1500 in each of its four runs (seed 20261110), 0 differ; `make
  diff-xml` — 4000 documents (seed 20261114), 0
  DIFFER, and 3000 trees that come back the same; `make reftests` — 502 pairs
  from 808 pages, 359 agree, 143 disagree, 0 could not be graded, and the
  ledger holds exactly those 143; `make diff-selectors` — 5542 questions, 0
  disagree, 0 cascade drift; `make diff-selection` — 200 cases, 4239 graded
  answers, 0 disagreements; `make diff-collections` — 4412 graded answers, 0
  disagreements; `make diff-computed` — 2646 graded answers, 13 disagreements
  as the ledger has them; `make diff-rules` — 7718 graded answers, 0
  disagreements; `make diff-declarations` — 5937 graded answers, 19
  disagreements as the ledger has them; `make diff-style-api` — 4340 graded
  answers, 7 disagreements as the ledger has them; `make diff-ranges` — 5402
  graded answers, 0 disagreements; `make diff-walkers` — 4387 graded answers,
  0 disagreements; `make verify-svg-ctm` — 72/72 match Chromium; and the six
  `main` has added since the first run, `make diff-refusals` — 200 cases, 4426
  graded answers, 0 disagreements, `make diff-refusals-mutation`, `make
  refusals-selftest`, `make diff-values` — 200 cases, 4626 graded answers,
  1081 disagreements as the ledger has them, `make diff-values-mutation` and
  `make values-selftest`. `make fuzz` is not one of them: it was not run here,
  and CI runs it.
- They were run before on four earlier heads, and each exited 0 every time:
  with `main` `d0c8f7a1` in it (the eighteen that need no download and no
  extra module), with `main` `5b54aed3` in it (all twenty, 13:12–13:21 UTC),
  with `main` `0870c98d` in it (all twenty-three, 19:34–19:43 UTC, the
  figures above with 917 suites) and with `main` `85011f7c` in it (all
  twenty-three, 20:26–20:35 UTC, the figures above without the three values
  gates). `main` moved by #927, #929, #933, #934, #936, #942, #945, #947 and
  #950 between the first run and the second, and `src/js/DomStyleBindings.cpp`
  is among what they changed. It moved again by #946, #948, #953, #954, #957,
  #958, #961, #962 and #969, of which #961 and #962 change
  `src/js/DomStyleBindings.cpp`. A third time, by 35 commits to `85011f7c` —
  #955, #965, #967, #972 and the landing session's own — which change
  `src/js/JsLexer.cpp`, `src/js/JsParser.cpp` and
  `src/render/FontRenderer.cpp` and add suites 955 and 965. And a fourth
  time, by 5 commits to `13f5445c` (#973), which add the values differential,
  its ledger and its two controls: no engine file at all. Each time the gates
  were run again on the merge that carries the change.
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base
  origin/main` and `python3 tools/ci/check_numbers.py`: 0 failures, on the
  merged head with these documents.
- `make -j1 asan-suite SUITE=tests/suites/930-getcomputedstyle-answers-for-before-and-after.cpp`:
  PASSED, exit 0; `make -j1 asan-suite SUITE=tests/suites/776-backdrop-is-author-addressable.cpp`:
  PASSED, exit 0 — on the merged head `c91f5791` (`main` `0870c98d` in it),
  19:44–20:13 UTC, the whole engine built again under the sanitizers and both
  suites run in it; and on `1d12453c` before that, 14:00 UTC. The files this
  phase changes are the same on the head this pull request ends on. One
  compile at a time: under
  the sanitizer flags `tests/test_suite.cpp` holds 2.1 GB and
  `src/js/DomStyleBindings.cpp` 1.7 GB, which is all this sandbox's 3.9 GB
  between them.

## 4. What is still open

- **The other pseudo-elements.** `getComputedStyle(el, "::first-line")`,
  `"::first-letter"`, `"::selection"`, `"::marker"`, `"::placeholder"`,
  `"::highlight(x)"`, `"::target-text"`, `"::file-selector-button"`,
  `"::column"` and `"::details-content"` answer the element's own style where
  both references compute a pseudo-element; a name that is not a
  pseudo-element's (`"::foo"`, `":: cue"`, `"::part(x)"`, `"::slotted(p)"`,
  `"::before "` with a space after it) answers the element's own style where
  both references answer an empty declaration. Of the 102 answers for 34 forms
  of the second argument (colour, `content`, `display`), the two references
  agree on 92 and the engine gives 65. The script matcher does not know those
  names either (`p:first-line span` is a selector, `:not(::marker)` matches
  every element, `p::highlight(x)` is a `SyntaxError`), a sheet's parser keeps
  a `:not(::first-line)` that matches every element, and `::backdrop` inside
  `:is()` or `:where()` is still not a selector in either parser. That is the
  row this pull request adds:
  `docs/tasks/930-getcomputedstyle-answers-the-elements-own-style-for-every-other.md`.
- **The box's used size where the layout decides it.** A flex item that
  grows, a vertical writing mode, a `display` keyword the cascade does not map
  (`-webkit-box`, `-webkit-flex`, `ruby-text`), an empty box that stretches in
  a container with no height, a grid row the container's height does not fix:
  the box keeps its computed value or the engine's own measure. And where the
  engine's layout of the originating element differs from a browser's — the
  user-agent sheet's margins and paddings, the `input` types that are not
  replaced — the box's containing block does too. That is the second row this
  pull request adds:
  `docs/tasks/930-a-generated-boxs-used-size-is-not-answered-where-the-layout-decides-it.md`.
- **The other used lengths of a laid-out box, and of the element.**
  `min-width` and `min-height` read `auto` where Chromium gives `0px`; an
  `auto` margin reads `auto` where Chromium gives the used margin; the insets
  of an absolutely positioned box read `auto`, or the percentage as written,
  where Chromium gives the used offset; and the `right` and `bottom` of a
  relatively positioned box read `auto` where Chromium gives the offset from
  `left` and `top`. Each is wrong on the element itself as much as on the box,
  so this phase did not take it; it is in the second row this pull request
  adds:
  `docs/tasks/930-a-generated-boxs-used-size-is-not-answered-where-the-layout-decides-it.md`.
- **A generated box is not laid out as a box of its own.** A `::before` or
  `::after` with `display: block` adds no line to its originating element
  (`24px` in Chromium, `12px` here; `42px` against `12px` with `height: 30px`
  on the box), and one with `display: inline-block` makes the element
  `21.7119px` high where Chromium gives `12px`. The landing session named it
  at 19:56 UTC as older than this pull request, and it is the same on `main`
  (`0870c98d`) as with it: `generated_run` lays the box's `content` out as a
  text box whatever its `display`. That is the third row this pull request
  adds:
  `docs/tasks/930-a-block-level-generated-box-is-not-counted-in-the-elements-height.md`.
- **An element that is a flex or grid item is not blockified.** A `span` in a
  `display: flex` container reads `display: inline`, `width: auto` and
  `height: auto` in the engine, where Chromium 158 reads `block`, `6.03125px`
  and `12px`. This phase blockified the generated box, whose size it answers,
  and left the element's own reading as finding 940 made it; it has no row of
  its own yet.
- **The `content` value forms** above, which are the element's own answers as
  much as the box's: `docs/tasks/847-a-string-is-not-serialised-canonically.md`,
  and for `var()`, `docs/tasks/806-var-is-answered-as-its-text.md`.
- **`styleElement.disabled = true`** takes no sheet out of the cascade, though
  `document.styleSheets[i].disabled = true` does; the `disabled` attribute set
  after insertion is ignored by both references as well.
- **`container-name` and `container-type`** read `""` rather than `none` and
  `normal`, on the element as on the box. It is a computed value of the
  element's own, and this phase did not take it:
  `docs/tasks/806-a-computed-style-differential.md`.
- **`::backdrop` inherits from nothing**, where both references inherit from
  the originating element. That is Phase 776's reading of the Fullscreen
  definition, [csswg#7845](https://github.com/w3c/csswg-drafts/issues/7845)
  is open on it, and nothing here changed it.
