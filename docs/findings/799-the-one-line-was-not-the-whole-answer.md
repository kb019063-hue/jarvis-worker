# Finding 799 — the one line was not the whole answer

Status: **resolved**. A rule that styles `::before` or `::after` takes the
specificity of its `:is()`, `:not()` and `:has()` arguments, and `:host()` is
a pseudo-class plus its argument, since Phase 799. What is still open is not
this count: a script cannot read the computed style of `::before` or
`::after`, and a shadow tree's `:host` rules do not reach the host element's
own style — two rows under the task's. Phase 799,
`docs/phases/799-generated-content-rules-take-the-specificity-of-their-arguments.md`.

## The finding

The task's note said what the fix is: *The answer is the `specificity_of`
lambda of `cascade_pseudo_element` … The one line `if (which != 3 ||
!sel.any_dynamic_specificity) return sel.specificity();` is the whole of the
difference.* It is the first of four. The other three are in the lines around
it, and each is a question the two references answer differently from the
lambda Phase 776 left behind. 96 pairs of rules, each asked in both orders in
jsdom 31.0.0 and Chromium 158.0.8127.0, 192 answers:

| rules, in the order written | both references | before | the one line alone | Phase 799 |
| :--- | :--- | :--- | :--- | :--- |
| `p::before`, `:is(.zz, p)::before` | 2 | 2 | 2 | 2 |
| `:is(.zz, p)::before`, `p::before` | 2 | 2 | 1 | 2 |
| `#p #q #x::before`, `:is(#p) #q #x::before` | 2 | 1 | 1 | 2 |
| `:is(#p) #q #x::before`, `#p #q #x::before` | 1 | 1 | 1 | 1 |
| `:host(.a)::before`, `:host::before` | 2 | 1 | 1 | 2 |
| `:host(#x)::before`, `:host(.a)::before` | 2 | 1 | 1 | 2 |

1. **Which argument.** Selectors 4 §17, as it reads on 5 December 2026: "The
   specificity of an `:is()`, `:not()`, or `:has()` pseudo-class is replaced
   by the specificity of the most specific complex selector in its selector
   list argument", and its example, "`:is(em, #foo)` has a specificity of
   (1,0,0) … when matched against any of `<em>`, `<p id=foo>`, or
   `<em id=foo>`" — matched or not. Phase 776's lambda asked
   `matching_specificity(*element)`, the argument that matches, for `:is()`
   alone. So `:is(.zz, p)::before` was (0,0,2) on a `p`, where both references
   say (0,1,1). `::backdrop` has answered this way since Phase 776.
2. **Whose element.** For every part of a selector the lambda asked the
   originating element: `:is(#p) #q #x::before` was answered from `#x`, which
   `#p` does not match, so the pseudo-class kept its static class and the rule
   was (2,1,1) where it is (3,0,1). With (1) no element is asked and the case
   is gone. (The first version of this phase handed the lambda the element
   each part matched, through `match_selector_impl` and
   `matches_selector_for_pseudo`; the measurement made the plumbing
   unnecessary, and it was taken out again.)
3. **`:host()`.** CSS Shadow 1 §3.1: "The specificity of `:host()` is that of
   a pseudo-class, plus the specificity of its argument." The parser does not
   mark `:host()` as one whose specificity is not fixed, so the lambda's early
   return would have left it at one class whatever else changed:
   `:host(.a)::before` was (0,1,1) where both references say (0,2,1).
4. **Once per selector, not once per declaration.** The lambda ran for every
   declaration of every matching rule and answered the same thing each time.

Why nothing noticed: Phase 776's suite holds the pseudo-element's cascade to
four cases — `:is(dialog)`, `:is(#d)`, `:where(#d)`, `:not(dialog)` — and the
task row's three cases are the same shape. Every one of them is a single
argument that matches, where "the argument that matches" and "the most
specific argument" are the same answer. The element's own rules, and the
script's matcher (`SelectorSpecificity::of_complex` in `src/dom/Selector.cpp`),
already counted the standard's way; only this lambda did not, and only for a
pseudo-element.

## What was done

`src/css/StyleResolver.cpp`, `cascade_pseudo_element`'s `specificity_of`:
`which != 3` is gone; `:is()` asks `most_specific()` as `:not()` and `:has()`
do; `:host()` keeps the class the static count gave it and adds its argument's
`most_specific()`; the result is computed once per selector. No other file of
the engine changed. The suite,
`tests/suites/799-generated-content-rules-take-the-specificity-of-their-arguments.cpp`,
holds 77 pairs of rules for a pseudo-element and 9 for the element's own
rules, in both orders, to the references' answers; with the source taken back
to `0c2e98b1` it stops on its first row's second order. Over the 192 answers
of the probe, 69 differ from Chromium before, 36 with the one line alone, and
18 after; the eighteen are listed in the phase write-up and none is a
specificity answer of a pseudo-element.

## What it says about the engine

- **A task's note is a reading of the code.** "The one line is the whole of
  the difference" was true of the line and not of the lambda. The three other
  differences were each a sentence in the standard that the lambda did not
  follow, and the measurement found them in one run because it asked both
  references every question the lambda answers, and not only the task's
  three.
- **A suite cannot tell two rules apart on the cases where they agree.**
  Phase 776's four cases pass under both rules, and so would a suite written
  from the task row alone. What separated them is a case where the more
  specific argument of an `:is()` is one that does not match, and a case
  where the argument is in a part that is not the subject.
