# `:is()` and `:not()` in a `::before` or `::after` rule count as one class

**Still open:** a rule that styles generated content is ordered by the parser's
static specificity, in which `:is()`, `:not()`, `:has()` and `:host()` are one
class each and their argument is not looked at. So `:is(dialog)::before`
(0,2,0) beats `dialog::before` (0,1,1) whichever is written first, where both
are (0,0,2) and the order settles it; `:is(#x)::before` (0,2,0) loses to
`#x::before` (1,1,0), where both are (1,0,1); and `:is(.a.b)::before` (0,2,0)
loses to `.a.b::before` (0,3,0), where both are (0,2,1). An element's own rules
are not affected — there the resolver asks the element, in
`match_selector_impl` — and `::backdrop` rules were given the same answer in
Phase 776.

## Files

`src/css/StyleResolver.cpp` (`cascade_pseudo_element`: the `specificity_of`
lambda returns `sel.specificity()` for `which` 1 and 2),
`include/litebird/css/StyleSheet.hpp` (`SimpleSelector::specificity`,
`PseudoClass::compiled_arg`), `src/dom/Selector.cpp`
(`SelectorSpecificity::of_list`, `SelectorList::most_specific`),
`include/litebird/dom/Selector.hpp`

## Described in

Selectors 4 §17;
[`docs/phases/776-backdrop-is-author-addressable.md`](docs/phases/776-backdrop-is-author-addressable.md)
§2, "The cascade";
[`docs/findings/776-backdrop-colour-lived-in-the-painter.md`](docs/findings/776-backdrop-colour-lived-in-the-painter.md)

## Note

Phase 776 wrote the answer for `::backdrop` and left `::before` and `::after`
as they were, because their cascade is not that phase's task. The answer is
the `specificity_of` lambda of `cascade_pseudo_element`: it takes each part's
static count and replaces the class of every functional pseudo-class that has
a `compiled_arg` with the specificity of the argument list — the most specific
selector that matches for `:is()`, the most specific selector for `:not()`
and `:has()`. The one line `if (which != 3 || !sel.any_dynamic_specificity)
return sel.specificity();` is the whole of the difference. The cases belong in
a suite beside Part 2 of
`tests/suites/776-backdrop-is-author-addressable.cpp`, which has them for
`::backdrop`: `:is(dialog)`, `:is(#d)`, `:where(#d)` and `:not(dialog)`
against a type selector of the same specificity.
