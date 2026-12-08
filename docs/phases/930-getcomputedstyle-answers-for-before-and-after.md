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
  originating element (CSS Generated Content 3 §2.1).
- **Every walk to a parent started in the wrong place.** The inherited value
  in `computed_longhand`, the `font-size` chain, the `font-weight` walk,
  `currentcolor` in `resolved` and `decoration_color_is_currentcolor` each
  walk up the tree with a block; none could start at the element with the
  box's block in hand.

## 2. What changed

- **`src/js/DomWindowBindings.cpp`** — the second argument names `before` or
  `after` for `::before`, `:before`, `::after` and `:after`, ASCII
  case-insensitively, beside `::backdrop`. What is not one of those six
  spellings is the element's own style, as it was.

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
    Content 3 §2.1), and `used_content_size` is false for it: a width in `em`
    is against the inherited font size, a width in per cent stays a
    percentage.
  - The element's `style` attribute is not the box's — no inline declarations
    are collected for a pseudo-element — and what it sets that is inherited is
    inherited.
  - A box is answered for an element that generates none — `display: none`, an
    `img`, an `input`, a `br` — with `display: inline` and whatever the rules
    give it, as both references answer.

- **`src/dom/Selector.cpp`, `include/litebird/dom/Selector.hpp`** —
  `parse_pseudo` records `before` and `after`, with their legacy one-colon
  spellings, as the pseudo-element of the compound, as it has recorded
  `backdrop` since Phase 776; `parse_list` takes a flag that lets `:is()` and
  `:where()` hold one. On `main` a compound that named `::before` was a
  pseudo-class that matches nothing, so `p::before span` parsed, `p:not(::before)`
  matched every `p` and `p:has(::before)` matched none. What the matcher
  answers now, in `querySelectorAll`, `matches` and `insertRule`, each read
  from both references:

  | selector | engine | Chromium 158 | jsdom 31 |
  |---|---|---|---|
  | `p::before`, `::before`, `p::after`, `p:before` | 0 | 0 | 0 |
  | `:is(::before)`, `:where(p::before)`, `p:is(::before)`, `p:is(:before)` | 0 | 0 | 0 |
  | `:is(p::before, p)` | 1 | 1 | 1 |
  | `p:not(::before)`, `p:has(::before)`, `:not(p::before)`, `p:not(:before)` | `SyntaxError` | `SyntaxError` | `SyntaxError` |
  | `p::before span`, `p::before > span`, `p::before.x`, `p::before::after`, `p:before span` | `SyntaxError` | `SyntaxError` | `SyntaxError` |
  | `p::before:hover` | `SyntaxError` | `SyntaxError` | 0 |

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
  `main`'s own (`d0c8f7a1`, the merge's second parent) and the engine rebuilt,
  it fails with 132 wrong answers, the first of them
  `task: ::before color: got rgb(4, 4, 4), want rgb(1, 1, 1)`; with the files
  back it passes again.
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
  32 the second argument's other forms, 8 and 8 the two pages of `content`
  value forms, 5 `container-name`, `container-type` and the logical insets, 5
  custom properties, 2 `styleElement.disabled = true`, 1 and 1 the `display`
  and `inline` pages. `main` has since merged #917 (logical insets) and #940
  (blockification), which answer two of those causes as the references do.
- On the tree this pull request lands with (`main` `d0c8f7a1` in it), five
  pages of the same kind: 215 answers, the references agree on 199, the engine
  gives 160 of those. The 39: 27 are the second argument's other forms (below),
  8 are `content` values (`'y'` is not `"y"`, `attr(data-x)` is not `"hello"`,
  `var(--v)` is not `"z"`, `"\201C"` is not `"“"`, `5` and
  `url("x.png") alt` are not `none`, a gradient keeps its colour names), and 4
  are `container-name` and `container-type`, which read `""` where both
  references read `none` and `normal`, on the element as on the box. The
  logical insets (8 answers) and the blockified `display` (14) agree
  throughout.

GATES_PLACEHOLDER

## 4. What is still open

- **The other pseudo-elements.** `getComputedStyle(el, "::first-line")`,
  `"::first-letter"`, `"::selection"`, `"::marker"`, `"::placeholder"`,
  `"::highlight(x)"`, `"::target-text"`, `"::file-selector-button"`,
  `"::column"` and `"::details-content"` answer the element's own style where
  both references compute a pseudo-element; a name that is not a
  pseudo-element's (`"::foo"`, `":: cue"`, `"::part(x)"`, `"::slotted(p)"`,
  `"::before "` with a space after it) answers the element's own style where
  both references answer an empty declaration. The script matcher does not
  know those names either (`p:first-line span` is a selector, `:not(::marker)`
  matches every element), and `::backdrop` inside `:is()` or `:where()` is
  still not a selector in either parser. That is the row this pull request
  adds: `docs/tasks/930-getcomputedstyle-answers-the-elements-own-style-for-every-other.md`.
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
