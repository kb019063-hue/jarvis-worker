# `getComputedStyle` does not answer for `::before` or `::after`

`getComputedStyle(el, "::before")` and `getComputedStyle(el, "::after")` answered the element's own
computed style. With `:is(#x)::before{content:"x";color:rgb(1,1,1)}` and `#x{color:rgb(4,4,4)}` on
`<p id=x class="a b">`, the engine answered `rgb(4, 4, 4)` for the pseudo-element's `color` and `normal` for its
`content`; Chromium 158.0.8127.0 and jsdom 31.0.0 both answer `rgb(1, 1, 1)` and `"x"`. Only `"::backdrop"` was
computed for a pseudo-element, since Phase 776: `make_style(realm, element, computed, pseudo_element)` takes the
name and `compute_block` asks `matching_specificity_for_pseudo(element, pseudo_element)` for the rules that name
it, and nothing else in `src/js/DomStyleBindings.cpp` read a pseudo-element's name. Measured on 5 December 2026
while Phase 799 was making the cascade of `::before` and `::after` order rules by the specificity of their `:is()`
and `:not()` arguments, which the two references read through this call.

**`getComputedStyle` answers for `::before` and `::after`** since Phase 930 ([phase](../phases/930-getcomputedstyle-answers-for-before-and-after.md),
[finding](../findings/930-a-generated-box-had-a-cascade-no-script-could-read.md)): the two names, with their legacy
single-colon spellings, answer the computed style of the generated pseudo-element, with the element as its
originating element (CSSOM 1 §7, CSS Pseudo-Elements 4 §4.1). On the page above the engine answers `rgb(1, 1, 1)` and `"x"`, as the two
references do. The suite of Phase 930 reads 402 answers from pages of its own, and the layout's
`resolve_pseudo_element` picks the same rule as the script for each of 24 cascades. 165 of the 402 are
of a box that is laid out — its `width` and `height`, which are the used size and not the computed
value, and the `display` it is blockified to when it is a flex or grid item — which the landing session
asked for on 8 December 2026: `main` had answered them with the element's own size, for no good reason.

**Still open:** nothing of it. What the other pseudo-elements answer is another row:
`docs/tasks/930-getcomputedstyle-answers-the-elements-own-style-for-every-other.md`; and where a
generated box's used size is the layout's to decide:
`docs/tasks/930-a-generated-boxs-used-size-is-not-answered-where-the-layout-decides-it.md`.

## Files

`src/js/DomStyleBindings.cpp` (`computed_style`, `make_style`, `compute_block`), `src/css/StyleResolver.cpp`
(`resolve_pseudo_element`, which the layout asks for the generated box's style), `tests/suites/`

## Described in

CSSOM 1 §7 (`getComputedStyle(elt, pseudoElt)`: the resolved values computed for the given pseudo-element of
`elt`; CSS Pseudo-Elements 4 §4.1 names `elt` its originating element); jsdom 31.0.0 and Chromium 158.0.8127.0, measured on 5 December 2026 with the two installs
`make diff-selectors` uses (`build/jsdom`, `build/reference`)

## Note

**A cascade nobody can read is still a cascade.** The suite of Phase 799 held the generated box's cascade through
`resolve_pseudo_element`, because a script could not ask for it: the second argument of `getComputedStyle` was accepted
for `::backdrop` alone, and for any other name the element's own block was returned. A page that read
`getComputedStyle(el, "::before").content` to decide what an icon font drew got `normal` and the element's colour.
