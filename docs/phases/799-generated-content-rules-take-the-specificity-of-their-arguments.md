# Phase 799 — a `::before` or `::after` rule takes the specificity of its `:is()`, `:not()` and `:has()` arguments

A rule that styles generated content was ordered by the parser's static
specificity, in which `:is()`, `:not()`, `:has()` and `:host()` are one class
each and their argument is not looked at. Phase 776 had given `::backdrop` the
answer of Selectors 4 §17 and left `::before` and `::after` as they were. The
task's note said the difference is one line of `cascade_pseudo_element`'s
`specificity_of` lambda. It is three lines more than that, and each of the
three is a question the two references answer differently from the lambda
Phase 776 left behind. [Finding 799](../findings/799-the-one-line-was-not-the-whole-answer.md)
records what the one line missed, and why nothing had noticed.

## What both references answer

Two rules per case, the first painting `rgb(1, 1, 1)` and the second
`rgb(2, 2, 2)`, and every pair asked in both orders. The winner is read from
`getComputedStyle(el, "::before").color`, in **jsdom 31.0.0** (`build/jsdom`)
and in **Chromium 158.0.8127.0** (`build/reference`, driven by
`puppeteer-core` 26.0.0) — the two installs `make diff-selectors` uses. The
page is `<div id=p><div id=q><p id=x class="a b">t<span>s</span></p></div></div>`,
so `#x` has a `div` ancestor with an id, a `div` ancestor without one, two
classes and a `span` child; the `dialog` cases put a `dialog` in its place.
96 pairs were asked, 192 answers: 82 for a pseudo-element, 4 for a shadow
tree's `:host` rules on the host element itself, and 10 for the element's own
rules. The engine's columns are the same cases through
`resolve_pseudo_element`, `resolve_backdrop` and `resolve_style`, before the
phase, with the task's one line alone, and after.

Each row is one written order, and the number is the rule that paints: 1 or 2.
A row decided by specificity has the same answer in both orders; a row decided
by order has one answer in each.

| rules, in the order written | jsdom 31 | Chromium 158 | before | the one line alone | Phase 799 |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `dialog::before`, `:is(dialog)::before` | 2 | 2 | 2 | 2 | 2 |
| `:is(dialog)::before`, `dialog::before` | 1 | 1 | 2 | 1 | 1 |
| `#x::before`, `:is(#x)::before` | 2 | 2 | 1 | 2 | 2 |
| `:is(#x)::before`, `#x::before` | 1 | 1 | 1 | 1 | 1 |
| `.a.b::before`, `:is(.a.b)::before` | 2 | 2 | 1 | 2 | 2 |
| `:is(.a.b)::before`, `.a.b::before` | 1 | 1 | 1 | 1 | 1 |
| `#x::before`, `:not(#q)::before` | 2 | 2 | 1 | 2 | 2 |
| `:not(#q)::before`, `#x::before` | 1 | 1 | 1 | 1 | 1 |
| `p::before`, `:not(div, span)::before` | 2 | 2 | 2 | 2 | 2 |
| `:not(div, span)::before`, `p::before` | 1 | 1 | 2 | 1 | 1 |
| `p::before`, `:is(.zz, p)::before` | 2 | 2 | 2 | 2 | 2 |
| `:is(.zz, p)::before`, `p::before` | 2 | 2 | 2 | 1 | 2 |
| `#x::before`, `:is(#x):is(.a)::before` | 2 | 2 | 1 | 2 | 2 |
| `:is(#x):is(.a)::before`, `#x::before` | 2 | 2 | 1 | 2 | 2 |
| `#x::before`, `:is(#p #x)::before` | 2 | 2 | 1 | 2 | 2 |
| `:is(#p #x)::before`, `#x::before` | 2 | 2 | 1 | 2 | 2 |
| `#p #x::before`, `:is(#p) #x::before` | 2 | 2 | 1 | 1 | 2 |
| `:is(#p) #x::before`, `#p #x::before` | 1 | 1 | 1 | 1 | 1 |
| `p #x::before`, `:is(#p, div) #x::before` | 2 | 2 | 2 | 2 | 2 |
| `:is(#p, div) #x::before`, `p #x::before` | 2 | 2 | 2 | 1 | 2 |
| `#q > #x::before`, `:is(div#q) > #x::before` | 2 | 2 | 1 | 1 | 2 |
| `#p #q #x::before`, `:is(#p) #q #x::before` | 2 | 2 | 1 | 1 | 2 |
| `dialog::after`, `:is(dialog)::after` | 2 | 2 | 2 | 2 | 2 |
| `:is(dialog)::after`, `dialog::after` | 1 | 1 | 2 | 1 | 1 |
| `#x::backdrop`, `:is(#x)::backdrop` | no answer | 2 | 2 | 2 | 2 |
| `:is(#x)::backdrop`, `#x::backdrop` | no answer | 1 | 1 | 1 | 1 |
| `#p #x::backdrop`, `:is(div#p) #x::backdrop` | no answer | 2 | 1 | 1 | 2 |
| `:is(div#p) #x::backdrop`, `#p #x::backdrop` | no answer | 2 | 1 | 1 | 2 |
| `:host::before`, `:host(.a)::before` | 2 | 2 | 2 | 2 | 2 |
| `:host(.a)::before`, `:host::before` | 2 | 2 | 1 | 1 | 2 |
| `:host(.a)::before`, `:host(#x)::before` | 2 | 2 | 2 | 2 | 2 |
| `:host(#x)::before`, `:host(.a)::before` | 2 | 2 | 1 | 1 | 2 |
| `p`, `:is(.zz, p)` — the element's own rules | 2 | 2 | 2 | 2 | 2 |
| `p #x`, `:is(#p, div) #x` — the element's own rules | 2 | 2 | 2 | 2 | 2 |

The first six rows are the task's own three cases, each in both orders: before
the phase `:is(dialog)::before` beat `dialog::before` whichever was written
first, and `:is(#x)::before` and `:is(.a.b)::before` lost to the selector they
wrap. jsdom 31 has no `showModal()`, so it answers no `::backdrop` row; it
answers the other 180, and all 180 as Chromium does.

Over the 192 answers: **69 differ from Chromium before the phase, 36 with the
task's one line alone, and 18 after it.** None of the eighteen is a
specificity answer of a pseudo-element. Eight are the host element's own
rules, which this phase does not touch (the first task under "What is still
open"); six are cases where no rule applies and the engine's inherited text
colour is `rgb(34, 34, 34)` where the references' is `rgb(0, 0, 0)`; one is
`:matches(p)`, which the engine takes as `:is()` and Chromium does not know;
three are a selector list inside `:host()`, which the engine parses and
Chromium drops.

## What changed

`src/css/StyleResolver.cpp`, the `specificity_of` lambda of
`cascade_pseudo_element`, and nothing else in the engine.

1. **`which != 3` is gone.** Every pseudo-element is answered this way:
   `::before` and `::after` beside `::backdrop`.
2. **`:is()` asks `most_specific()`**, as `:not()` and `:has()` already did —
   the most specific complex selector in the argument list, *matched or not*.
   Selectors 4 §17: "The specificity of an `:is()`, `:not()`, or `:has()`
   pseudo-class is replaced by the specificity of the most specific complex
   selector in its selector list argument", and its example, "`:is(em, #foo)`
   has a specificity of (1,0,0) … when matched against any of `<em>`,
   `<p id=foo>`, or `<em id=foo>`". Phase 776's lambda asked
   `matching_specificity(*element)`, the argument that matches, so
   `:is(.zz, p)::before` was (0,0,2) on a `p` where both references say
   (0,1,1).
3. **`:host()` keeps its class and adds its argument's.** CSS Shadow 1 §3.1:
   "The specificity of `:host` is that of a pseudo-class. The specificity of
   `:host()` is that of a pseudo-class, plus the specificity of its argument."
   The parser does not mark `:host()` as one whose specificity is not fixed, so
   the lambda's loop would otherwise never have reached it.
4. **The specificity is computed once per selector**, not once per declaration.

Because (2) asks no element, a part that is not the subject needs nothing of
its own: `:is(#p) #q #x::before` is (3,0,1) whichever ancestor the matcher
walks to. The lambda used to ask the originating element for every part.

## How it was checked

- **A suite of its own**,
  `tests/suites/799-generated-content-rules-take-the-specificity-of-their-arguments.cpp`:
  77 of the probe's pseudo-element pairs and 9 of its pairs for the element's
  own rules, in both orders, each expected winner the references' own, and a
  block that holds the generated box's `content` and colour. `make suite SUITE=tests/suites/799-…` passes. It was
  made to fail first: with `src/css/StyleResolver.cpp` taken back to
  `0c2e98b1` and the engine rebuilt, it stops on its first row's second order,
  `s01` with `:is(dialog)::before` written first, at the `assert(got == want)`
  of line 180.
- **The element's own rules**, which already answered as the references do
  (the last two rows of the table, and the nine pairs of Part 8 in the suite):
  the generated boxes' cascade now agrees with them.
- **The gates**, run on each tree this pull request has had since its work
  was done: on its own (`ac2d4d52`, the engine and the suite), on the first
  merge of `main` (`e39c5642`, 34 commits: #789, #796, #798, #800 and #803
  landed) and on the second (`a275bcc0`, which adds #806 and is the head of
  this pull request). Every number below is the same in all three runs, except
  the count of suites (804, then 807: the three that came with `main`) and the
  pixels of one reftest pair that #798 changed. `make test` — all 807 engine
  test suites, and the
  cross-origin suite's 114 checks with 0 failures; `make conformance` — DOM
  tree construction 1973/1973; `make js-conformance` — 1154/1158, everyday
  90/90, 0 crashes and 0 timeouts; `make dom-conformance` — 678/678, everyday
  68/68; `make url-conformance` — 1188/1188; `make wpt` — 9570/9824 subtests
  in 190 files, 254 failing as listed; `make diff-trees` — 1500/1500, 0
  differ; `make reftests` — 502 pairs from 808 pages, 329 agree, 173 disagree,
  0 ungraded; `make security-websocket` — 66 checks, 0 failures. Every one of
  them exits 0.
- **`make diff-selectors`**, which asks which of two rules wins and must not
  have moved: 18/18 controls pass; 400 cases, 3160 selectors and 794 pairs
  asked; 5542 questions, 5542 agree, 0 disagree; 0 cases refused; 0 cascade
  drift. It exits 0.
- **The suite under the sanitizers**: `make -j2 asan-suite SUITE=tests/suites/799-…`
  (AddressSanitizer and UndefinedBehaviorSanitizer, the suite compiled `-O0 -g0`),
  run on both merged trees, `e39c5642` and `a275bcc0`, after their pushes. It
  passes each time: 86 pairs of rules, in both orders, with no report from
  either.

## What is still open

- **A script cannot read the computed style of `::before` or `::after`.**
  `getComputedStyle(el, "::before")` answers the element's own colour and
  `normal` for `content`, where both references answer the pseudo-element's.
  Only `"::backdrop"` is computed for a pseudo-element (Phase 776). The suite
  reads the cascade through `resolve_pseudo_element` for that reason.
  [Task 799](../tasks/799-getcomputedstyle-does-not-answer-for-before-or-after.md).
- **A shadow tree's `:host` rules do not reach the host element's own style.**
  The layout resolver applies them and counts `:host()` as one class, where
  Chromium and jsdom count a pseudo-class plus the argument;
  `getComputedStyle(host)` does not see the shadow tree's rules at all.
  [Task 799](../tasks/799-a-shadow-trees-host-rules-do-not-reach-the-host-elements-own-style.md).
- **`:matches()`** is taken as `:is()` here and is not a selector in Chromium,
  which drops the rule. Not touched: it is the parser's grammar, not a count.
- **A selector list, or no argument, inside `:host()`**: the engine parses
  `:host(.a, #x)` and `:host()`, Chromium drops both (the syntax is
  `:host(<compound-selector>)`). For a list the engine counts a pseudo-class
  plus the most specific selector of the list.
- **`::before` and `::after` are counted as classes** by the parser's static
  count, where Selectors 4 §17 counts a pseudo-element as a type selector;
  Phase 776 recorded it and made `::backdrop` a type. Every rule of a
  pseudo-element's cascade names exactly one, so the totals here are one class
  more than the standard's and the order is the same. Not touched.
