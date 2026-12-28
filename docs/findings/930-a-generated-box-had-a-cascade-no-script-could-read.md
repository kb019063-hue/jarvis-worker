# Finding 930 — a generated box had a cascade no script could read

**Severity:** medium. Nothing crashed and nothing painted differently: the
layout had the box's style and drew with it. What was wrong was the answer to
a standard call. `getComputedStyle(el, "::before")` and
`getComputedStyle(el, "::after")` returned the element's own computed style,
so a script that reads a generated box — an icon font's glyph, a counter, a
quote mark — to decide what to draw next read the element's colour and
`content: normal`.

**Found in:** Phase 776 (#776, Whimbrel), which gave `getComputedStyle` its
second argument for `::backdrop` and wrote down that `::before` and `::after`
still returned the element's own style. Phase 799 (#799, Whimbrel) measured it
on 5 December 2026 while it made the generated box's cascade order its rules
by the specificity of their `:is()` and `:not()` arguments, and it became row
105.

## Where it came from

The computed reader (`src/js/DomStyleBindings.cpp`) answers one
`getComputedStyle` call from `compute_block`: the cascade for one element,
walking every rule of every sheet. For a pseudo-element it took the rules
whose subject names it, through `matching_specificity_for_pseudo` — and the
script matcher it parses sheets with recorded one pseudo-element, `backdrop`.
A compound that named `::before` was a pseudo-class that matches nothing, so
the reader found no rule for the box at all.

The reader's model of a pseudo-element was one flag, `Block::orphan`: no
element to take defaults, hints or an inline style from, and no parent to
inherit from. That is what the Fullscreen definition says of `::backdrop`, and
the opposite of what CSS Pseudo-Elements 4 §4.1 says of `::before` and
`::after`, whose originating element is their parent. Every walk to a parent
in the reader — the inherited value, the `font-size` chain, the `font-weight`
walk, `currentcolor`, `text-decoration-color` — began at the element's parent
or at the element with the element's own block, and so could not begin at the
element with the box's block in hand.

## Why it survived

- **The layout was right, so the engine's tests never asked the reader.**
  Phase 799's suite holds the generated box's cascade through
  `resolve_pseudo_element`, which is what the layout asks, and said why in its
  task's note: "A cascade nobody can read is still a cascade."
- **Phase 776's row was `::backdrop`.** Its suite pinned what the matcher did
  with `::before` — matches nothing, and `::before span` parses — which was
  true of a matcher that did not know `::before` was a pseudo-element.
- **The wrong answer is the element's own style**, which is a plausible
  answer: a page that reads `getComputedStyle(el, "::before").content` gets
  `normal`, and nothing in the page looks broken.

## Lesson

**A pseudo-element's computed style is three questions, and the reader had
one answer for all of them.** Which rules apply (those whose *subject*
compound names it, which the matcher has to record), who its parent is (the
originating element for a generated box, nobody for `::backdrop`), and where
each walk to a parent starts (at the element, with the box's own block
first). `getComputedStyle(el, "::before")` and `"::after"` now answer the
computed style of the generated box, with the element as its originating
element, as Chromium 158 and jsdom 31 do; the suite reads 402 answers, each
the answer the two references give on the suite's own pages, and the layout's
`resolve_pseudo_element` picks the same rule as the script for each of 24
cascades.

A second answer was wrong for the same reason, and the landing session sent
the first head back for it: `width` and `height`. CSSOM's resolved value is
the used size of a box that is laid out, and the reader answered the computed
value — `auto`, or the percentage as written. `main` had been right by
accident: it answered for the element, and an element is as wide as its
block-level generated box. The reader now works the box's size out from its
own computed style and the containing block the element's layout box gives
(CSS 2.1 §10.3, §10.6), and says so — the computed value stands — when the
box is not laid out or the size is the layout's to decide.

Making the matcher record `::before` and `::after` changed what it accepts,
as it should: nothing may follow a pseudo-element (`p::before span` is a
`SyntaxError` in both references, and was a selector here), `:not(::before)`
and `:has(::before)` are not selectors (they matched every element and none),
and `:is()` and `:where()` take one and match nothing with it. One assertion
of Phase 776's suite said `::before span` parses; it says the opposite now.

## What it still costs

- The other pseudo-elements are not computed at all: `::first-line`,
  `::first-letter`, `::selection`, `::marker`, `::placeholder`,
  `::highlight(x)`, `::target-text`, `::file-selector-button`, `::column` and
  `::details-content` answer the element's own style, and a name that is not a
  pseudo-element's answers it too where both references answer an empty
  declaration. The matcher does not know those names either, and `::backdrop`
  inside `:is()` or `:where()` is still not a selector in either parser. That
  is row `docs/tasks/930-getcomputedstyle-answers-the-elements-own-style-for-every-other.md`.
- The box's used size is not answered where the layout alone knows it: a flex
  item that grows, a vertical writing mode, a `display` keyword the cascade
  does not map (`-webkit-box`, `-webkit-flex`, `ruby-text`), an empty box that
  stretches in a container with no height, a grid row the container's height
  does not fix; and it follows the engine's own layout of the originating
  element where that differs from a browser's. That is row
  `docs/tasks/930-a-generated-boxs-used-size-is-not-answered-where-the-layout-decides-it.md`.
- The computed `content` value keeps its single quotes, its escapes, its
  `attr()` and `var()` unevaluated, and takes `5` and `url("x.png") alt` as
  they are written — on the element as on the box.
- `::backdrop` still inherits from nothing, which is Phase 776's reading of
  the Fullscreen definition against both references.
