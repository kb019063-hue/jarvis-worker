# `getComputedStyle` does not answer for `::before` or `::after`

**Still open:** `getComputedStyle(el, "::before")` and `getComputedStyle(el, "::after")` answer the element's own
computed style. With `:is(#x)::before{content:"x";color:rgb(1,1,1)}` and `#x{color:rgb(4,4,4)}` on
`<p id=x class="a b">`, the engine answers `rgb(4, 4, 4)` for the pseudo-element's `color` and `normal` for its
`content`; Chromium 158.0.8127.0 and jsdom 31.0.0 both answer `rgb(1, 1, 1)` and `"x"`. Only `"::backdrop"` is
computed for a pseudo-element, since Phase 776: `make_style(realm, element, computed, pseudo_element)` takes the
name and `compute_block` asks `matching_specificity_for_pseudo(element, pseudo_element)` for the rules that name
it, and nothing else in `src/js/DomStyleBindings.cpp` reads a pseudo-element's name. Measured on 5 December 2026
while Phase 799 was making the cascade of `::before` and `::after` order rules by the specificity of their `:is()`
and `:not()` arguments, which the two references read through this call.

## Files

`src/js/DomStyleBindings.cpp` (`computed_style`, `make_style`, `compute_block`), `src/css/StyleResolver.cpp`
(`resolve_pseudo_element`, which the layout asks for the generated box's style), `tests/suites/`

## Described in

CSSOM 1 §6.5 (`getComputedStyle(elt, pseudoElt)`: the computed style of the pseudo-element, with the element as
its originating element); jsdom 31.0.0 and Chromium 158.0.8127.0, measured on 5 December 2026 with the two installs
`make diff-selectors` uses (`build/jsdom`, `build/reference`)

## Note

**A cascade nobody can read is still a cascade.** The suite of Phase 799 holds the generated box's cascade through
`resolve_pseudo_element`, because a script cannot ask for it: the second argument of `getComputedStyle` is accepted
for `::backdrop` alone, and for any other name the element's own block is returned. A page that reads
`getComputedStyle(el, "::before").content` to decide what an icon font drew gets `normal` and the element's colour.
