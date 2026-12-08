# `getComputedStyle` answers the element's own style for `::first-line` and every other pseudo-element

**Still open:** `getComputedStyle(el, "::first-line")`, `"::first-letter"`,
`"::selection"`, `"::marker"`, `"::placeholder"`, `"::highlight(x)"`,
`"::target-text"`, `"::file-selector-button"`, `"::column"` and
`"::details-content"` answer the element's own computed style. With
`#x::first-line{color:rgb(3,3,3)} #x::selection{color:rgb(4,4,4)}
#x::marker{color:rgb(5,5,5)}` on `<p id=x>t</p>`, Chromium 158.0.8127.0 and
jsdom 31.0.0 both answer `rgb(3, 3, 3)`, `rgb(4, 4, 4)` and `rgb(5, 5, 5)`
for the pseudo-element's `color` and `display: inline` (Chromium
`inline-block` for `::marker`); the engine answers `rgb(0, 0, 0)`, the
element's colour, and `display: block`. A name that is not a pseudo-element's
— `"::foo"`, `":: cue"`, `"::part(x)"`, `"::slotted(p)"`, and `"::before "`
with a space after it — is answered by both references with an empty
declaration (`color` is `""`, `content` is `""`, `display` is `""`), where the
engine answers the element's own style. `"::view-transition"` and
`"::scroll-marker"` the two references disagree on. Of the 92 answers on which
the references agree for 34 forms of the second argument (colour, `content`,
`display`), the engine gives 65; measured on 8 December 2026, while Phase 930
made `getComputedStyle` answer for `::before` and `::after`.

The script matcher does not know these names either. `p:first-line span` and
`p::first-letter span` are selectors there, and match nothing, where both
references throw `SyntaxError`; `:not(::first-line)`, `:not(::marker)`,
`:not(::selection)` and `:not(::placeholder)` match every element and
`:has(::first-line)` matches none, where both references throw. `::backdrop`
inside `:is()` or `:where()` is not a selector in either of the engine's
parsers, where both references take it and match nothing — `:is(::backdrop)`,
`:where(::backdrop)`, `p:is(::backdrop)` and `:is(::backdrop, p)` are
`ok:0`, `ok:0`, `ok:0` and `ok:1` there — and a sheet keeps such a rule. That
is what Phase 776 decided, and `tests/suites/776-backdrop-is-author-addressable.cpp`
holds it.

## Files

`src/js/DomWindowBindings.cpp` (the second argument of `getComputedStyle`),
`src/js/DomStyleBindings.cpp` (`compute_block`, `Block::orphan`,
`matching_specificity_for_pseudo`'s caller), `src/dom/Selector.cpp`
(`parse_pseudo`, `parse_list`), `src/css/CssParser.cpp`
(`parse_simple_selector`), `tests/suites/`

## Described in

CSSOM 1 §6.5 (`getComputedStyle(elt, pseudoElt)`); CSS Pseudo-Elements 4 §2
(`::first-line`, `::first-letter`), §3 (`::selection`), §6 (`::marker`,
`::placeholder`); Selectors 4 §3.2; `docs/phases/930-getcomputedstyle-answers-for-before-and-after.md`,
§4; `docs/phases/776-backdrop-is-author-addressable.md`, §4

## Note

Start from what each pseudo-element is: `::first-line` and `::first-letter`
are text of the originating element, `::selection` is selected text,
`::marker` a list item's marker, `::placeholder` an input's placeholder text.
Two questions follow. Which rules apply — the reader asks
`matching_specificity_for_pseudo` for the subject compound's name, and only
`before`, `after` and `backdrop` carry one today; `parse_pseudo` already
lists the other names as pseudo-elements, without recording them. And what a
pseudo-element inherits: `Block::orphan` says nobody, which is right for
`::backdrop` by the Fullscreen definition and wrong for the others, whose
originating element is their parent. An unknown name is the easier half: both
references answer a declaration with nothing in it, not the element's style.
Measure against `build/jsdom` and `build/reference`, the two installs
`make diff-selectors` uses, on the 34 forms of the second argument in the
probe of Phase 930.
