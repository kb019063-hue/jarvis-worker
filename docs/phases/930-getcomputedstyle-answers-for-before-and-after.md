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
    Content 3 §1), and `used_content_size` is false for it: a width in `em`
    is against the inherited font size, a width in per cent stays a
    percentage.
  - The element's `style` attribute is not the box's — no inline declarations
    are collected for a pseudo-element — and what it sets that is inherited is
    inherited.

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
read twice, by `getComputedStyle` and by `resolve_pseudo_element`; and the
task's page through `::after`.

## 3. Verification

- `make -j2 all`: exit 0.
- `make -j2 suite SUITE=tests/suites/930-getcomputedstyle-answers-for-before-and-after.cpp`:
  PASSED, exit 0, and it prints
  `[930] 237 answers on the generated boxes, 24 of them rules read by getComputedStyle and by the layout, agree with Chromium 158 and jsdom 31`.
- The suite was made to fail first. With the four engine files taken back to
  `main`'s own (`5b54aed3`, the second parent of the merge it was run on) and
  the engine rebuilt, it fails with 132 wrong answers, the first of them
  `task: ::before color: got rgb(4, 4, 4), want rgb(1, 1, 1)`; with the files
  back it passes again. That build is also where `main`'s answers in the table
  of §2 were read.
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

- The twenty gates, each exiting 0 on `1d12453c` (`main` `24e9063c` in it),
  14:01–14:12 UTC; the commit after it, the last of this pull request, changes
  comments and these documents only: `make test` — all 910 engine test suites,
  and the cross-origin suite's 114 checks with 0 failures; `make conformance`
  — DOM tree construction 1973/1973; `make js-conformance` — 1154/1158, 0
  crashes and 0 timeouts; `make dom-conformance` — 678/678; `make
  url-conformance` — 1188/1188; `make xml-conformance` — 1718/1718; `make wpt`
  — 9570/9824 subtests in 190 files, 254 failing as listed; `make diff-trees`
  — 1500/1500, 0 differ; `make diff-xml` — 4000 documents, 0 differ, and 3000
  trees that come back the same; `make reftests` — 502 pairs from 808 pages,
  359 agree, 143 disagree, 0 ungraded, and the ledger holds exactly those 143;
  `make diff-selectors` — 5542 questions, 0 disagree, 0 cascade drift; `make
  diff-selection` — 200 cases, 4239 graded answers, 0 disagreements; `make
  diff-collections` — 4412 graded answers, 0 disagreements; `make
  diff-computed` — 2646 graded answers, 13 disagreements as the ledger has
  them; `make diff-rules` — 7718 graded answers, 0 disagreements; `make
  diff-declarations` — 5937 graded answers, 239 disagreements as the ledger
  has them; `make diff-style-api` — 4340 graded answers, 25 disagreements as
  the ledger has them; `make diff-ranges` — 5402 graded answers, 0
  disagreements; `make diff-walkers` — 4387 graded answers, 0 disagreements;
  `make verify-svg-ctm` — 72/72 match Chromium. `make fuzz` is not one of
  them: it was not run here, and CI runs it.
- They were run before on two earlier heads, and each exited 0 every time:
  with `main` `d0c8f7a1` in it (the eighteen that need no download and no
  extra module) and with `main` `5b54aed3` in it (all twenty, 13:12–13:21
  UTC). `main` moved by #927, #929, #933, #934, #936, #942, #945, #947 and
  #950 between the first run and this one, and `src/js/DomStyleBindings.cpp`
  is among what they changed, which is why they were run again on the head
  that carries them all. It has moved again since `1d12453c`, by #946, #948,
  #953 and #954, which change `src/js/DomEventBindings.cpp`,
  `src/js/DomTraversalBindings.cpp`, `src/js/JsParser.cpp`,
  `src/render/Canvas2D.cpp` and six suites, and none of this pull request's
  files.
- `python3 tools/ci/check_suites.py` and
  `python3 tools/ci/check_docs.py --base origin/main`: 0 failures.
- `make -j1 asan-suite SUITE=tests/suites/930-getcomputedstyle-answers-for-before-and-after.cpp`:
  PASSED, exit 0; `make -j1 asan-suite SUITE=tests/suites/776-backdrop-is-author-addressable.cpp`:
  PASSED, exit 0. One compile at a time: under the sanitizer flags
  `tests/test_suite.cpp` holds 2.1 GB and `src/js/DomStyleBindings.cpp` 1.7 GB,
  which is all this sandbox's 3.9 GB between them.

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
