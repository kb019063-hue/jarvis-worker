# `:is()` and `:not()` in a `::before` or `::after` rule count as one class

**A rule that styles `::before` or `::after` takes the specificity of its `:is()`, `:not()` and `:has()`
arguments since Phase 799** ([phase](../phases/799-generated-content-rules-take-the-specificity-of-their-arguments.md),
[finding](../findings/799-the-one-line-was-not-the-whole-answer.md)): `cascade_pseudo_element`'s `specificity_of`
lambda answers for every pseudo-element, as it has for `::backdrop` since Phase 776. `:is(dialog)::before` and
`dialog::before` are both (0,0,2) and the order settles it; `:is(#x)::before` and `#x::before` are both (1,0,1);
`:is(.a.b)::before` and `.a.b::before` are both (0,2,1). The argument is the most specific complex selector of the
list, matched or not (Selectors 4 §17), so `:is(.zz, p)::before` is (0,1,1) on a `p`; a part that is not the subject
is not asked of the originating element, so `:is(#p) #q #x::before` is (3,0,1); and `:host()` is a pseudo-class plus
its argument (CSS Shadow 1 §3.1), so `:host(.a)::before` is (0,2,1). (This engine's count holds `::before` and
`::after` as classes, as Phase 776 recorded, so each of those totals is one class more than the standard's; every rule
of a pseudo-element's cascade has one, and the order is the same.) The element's own rules already counted this way
and are not touched. The task's note said the one line `if (which != 3 || !sel.any_dynamic_specificity) return
sel.specificity();` was the whole of the difference; it is the first of four, and the other three are what the two
references were asked.

**What is still open is not the count of a pseudo-element's rules.** A script cannot read the computed style of
`::before` or `::after`: `getComputedStyle(el, "::before")` answers the element's own colour and `normal` for
`content`, where both references answer the pseudo-element's
([task](799-getcomputedstyle-does-not-answer-for-before-or-after.md)). A shadow tree's `:host` rules do not reach
the host element's own style: the layout resolver counts `:host()` as one class where Chromium and jsdom count a
pseudo-class plus the argument, and `getComputedStyle(host)` does not see the shadow tree's rules at all
([task](799-a-shadow-trees-host-rules-do-not-reach-the-host-elements-own-style.md)). `:matches()` is taken as
`:is()` here and is not a selector in Chromium, which drops the rule; a selector list, or no argument, inside
`:host()` is parsed here and dropped by Chromium, whose syntax is `:host(<compound-selector>)`; and `::before` and
`::after` are still counted as classes by the parser's static count, which no cascade can tell.

## Files

`src/css/StyleResolver.cpp` (`cascade_pseudo_element`: `specificity_of` asks `most_specific()` for `:is()`, `:not()`,
`:has()` and `:host()`, for every `which`, once per selector),
`tests/suites/799-generated-content-rules-take-the-specificity-of-their-arguments.cpp`;
`include/litebird/css/StyleSheet.hpp` (`SimpleSelector::specificity`, `PseudoClass::compiled_arg`), `src/dom/Selector.cpp`
(`SelectorSpecificity::of_list`, `SelectorList::most_specific`), `include/litebird/dom/Selector.hpp` are where the
count and the list's most specific selector are read, and are unchanged

## Described in

Selectors 4 §17 as it reads on 5 December 2026 (`w3c/csswg-drafts`, `selectors-4/Overview.bs`); CSS Shadow 1 §3.1
(`css-shadow-1/Overview.bs`, the `:host` selector); jsdom 31.0.0 and Chromium 158.0.8127.0, measured on 5 December
2026 with the two installs `make diff-selectors` uses (`build/jsdom`, `build/reference`); and
[`docs/phases/776-backdrop-is-author-addressable.md`](../phases/776-backdrop-is-author-addressable.md) §2, "The cascade",
[`docs/findings/776-backdrop-colour-lived-in-the-painter.md`](../findings/776-backdrop-colour-lived-in-the-painter.md)

## Note

**The answer was already written for one pseudo-element, and the task was to give it to the other two.** Phase 776
wrote it for `::backdrop` and left `::before` and `::after` as they were, because their cascade is not that phase's
task. The lambda takes each part's static count and replaces the class of every functional pseudo-class that has a
`compiled_arg` with the specificity of the argument list; the cases are in Part 2 of
`tests/suites/776-backdrop-is-author-addressable.cpp` for `::backdrop` and in the suite of Phase 799 for all three.
What Phase 799 added is that the argument list's specificity is its most specific selector *matched or not*, which
is what §17 says and what the engine's own rules and script matcher already did; that a part which is not the
subject is never asked of the originating element; and that `:host()` is the one functional pseudo-class that keeps
its own class.
