# `getComputedStyle` answers the element's own style for `::first-line` and every other pseudo-element

**Still open:** `getComputedStyle(el, "::first-line")`, `"::first-letter"`,
`"::selection"`, `"::marker"`, `"::placeholder"`, `"::highlight(x)"`,
`"::target-text"`, `"::file-selector-button"`, `"::column"` and
`"::details-content"` answer the element's own computed style. With
`#x::first-line{color:rgb(3,3,3)} #x::selection{color:rgb(4,4,4)}
#x::marker{color:rgb(5,5,5)}` on `<p id=x>t</p>`, Chromium 158.0.8127.0 and
jsdom 31.0.0 both answer `rgb(3, 3, 3)`, `rgb(4, 4, 4)` and `rgb(5, 5, 5)`
for the pseudo-element's `color`, and `display: inline`, which Chromium gives
as `inline-block` for `::marker`; the engine answers `rgb(0, 0, 0)`, the
element's colour, and `display: block`. A name that is not a pseudo-element's
— `"::foo"`, `":: cue"`, and `"::before "` with a space after it — is answered
by both references with an empty declaration (`color` is `""`, `content` is
`""`, `display` is `""`), where the engine answers the element's own style.
CSSOM 1 also excludes `::slotted()` and `::part()` explicitly. **Done in Phase
1265:** the literal functional spellings beginning `::part(` or `::slotted(`
now give an empty, read-only declaration, including malformed arguments; the
other invalid names and escaped or commented spellings remain open
([phase](../phases/1265-shadow-pseudo-computed-style-is-empty.md),
[finding](../findings/1265-shadow-pseudo-arguments-returned-the-element.md)). `"::view-transition"` and `"::scroll-marker"` the two
references answer differently from each other: for `::view-transition` jsdom
says `display: inline` and Chromium `block`; for `::scroll-marker` Chromium
answers an empty declaration and jsdom `rgb(0, 0, 0)`, `normal`, `inline`. Of
the 92 answers on which the references agree for 34 forms of the second
argument (colour, `content`, `display`), the engine gives 65; measured on 8
December 2026, while Phase 930 made `getComputedStyle` answer for `::before`
and `::after`.

The script matcher does not know these names either. `p:first-line span` and
`p::first-letter span` are selectors there, and match nothing, where both
references throw `SyntaxError`; `:not(::first-line)`, `:not(::marker)`,
`:not(::selection)` and `:not(::placeholder)` match every element and
`:has(::first-line)` matches none, where both references throw; and
`p::highlight(x)`, `p::target-text`, `p::column` and `p::details-content` throw
`SyntaxError` where both references answer no element. `::backdrop` inside
`:is()` or `:where()` is not a selector to the script matcher, where both
references take it and match nothing with it: on
`<p id=x class=a>t<span>s</span></p><dialog>d</dialog>`, `:is(::backdrop)`,
`:where(::backdrop)`, `p:is(::backdrop)` and `:is(::backdrop, p)` select 0, 0,
0 and 1 elements there. That is what Phase 776 decided, and
`tests/suites/776-backdrop-is-author-addressable.cpp` holds it. A sheet's own
parser is further off. Of eight rules — `:is(::backdrop)`,
`:where(::backdrop)`, `p::first-line span`, `:not(::first-line)`,
`p::before span`, `:is(::before)`, `p::highlight(x)` and `p::target-text`,
each `color:red` — it keeps `p::first-line span`, `:not(::first-line)` and
`:is(::before)` and drops the other five, where both references keep
`:is(::backdrop)`, `:where(::backdrop)`, `:is(::before)`, `p::highlight(x)`
and `p::target-text` and drop the other three. The `:not(::first-line)` it
keeps matches every element, so on that page the paragraph's computed `color`
is `rgb(255, 0, 0)` in the engine and `rgb(0, 0, 0)` in both references.

## Files

`src/js/DomWindowBindings.cpp` (the second argument of `getComputedStyle`),
`src/js/DomStyleBindings.cpp` (`compute_block`, `Block::orphan`,
`Block::generated`), `src/dom/Selector.cpp` (`parse_pseudo`, `parse_list`,
`matching_specificity_for_pseudo`), `src/css/CssParser.cpp`
(`parse_simple_selector`), `tests/suites/`

## Described in

CSSOM 1 §7 (`getComputedStyle(elt, pseudoElt)`); CSS Pseudo-Elements 4
(Editor's Draft of 20 November 2026) §2.1 (`::first-line`), §2.2
(`::first-letter`), §3 (`::selection`, `::target-text`, `::highlight()`), §4.2
(`::marker`), §4.3 (`::placeholder`), §5.1 (`::file-selector-button`), §5.2
(`::details-content`), §7.3 (`getComputedStyle` for a highlight
pseudo-element); CSS Multi-column Layout 2 (`::column`); Selectors 4 §3.6.1,
§4.2–§4.5; `docs/phases/930-getcomputedstyle-answers-for-before-and-after.md`,
§4; `docs/phases/776-backdrop-is-author-addressable.md`, §4

## Note

Start from what each pseudo-element is: `::first-line` and `::first-letter`
are text of the originating element, `::selection` is selected text,
`::marker` a list item's marker, `::placeholder` an input's placeholder text.
Two questions follow. Which rules apply — the reader asks
`matching_specificity_for_pseudo` for the subject compound's name, and only
`before`, `after` and `backdrop` carry one today; `parse_pseudo` lists twelve
names as pseudo-elements and records those three, and `::highlight()`,
`::target-text`, `::column` and `::details-content` are not in its list at all,
so a selector that names one is a `SyntaxError`. And what a pseudo-element
inherits: `Block::orphan` says nobody, which is right for `::backdrop` by the
Fullscreen definition. The others are not one case: a tree-abiding
pseudo-element (`::marker`, `::placeholder`, and the element-backed
`::file-selector-button` and `::details-content`) inherits from its
originating element (CSS Pseudo-Elements 4 §4, §5); `::first-line` and
`::first-letter` stand in the box tree around the text they style, so that
inheritance runs through them (§2.1.3, §2.2.3); a highlight pseudo-element
takes every property the cascade does not give it from the corresponding
highlight pseudo-element of its originating element's *parent* element,
inherited or not (§3.2); and `::column` is a child of its multi-column
container. An unknown name is the easier half: both references answer a
declaration with nothing in it, not the element's style. Measure against
`build/jsdom` and `build/reference`, the two installs `make diff-selectors`
uses, on the 34 forms of the second argument in the probe of Phase 930.


**Mended in Phase 1763**
([phase](../phases/1763-a-pseudo-elements-computed-style-is-its-own.md),
[finding](../findings/1763-the-names-were-never-carried.md)): the named
pseudo-elements are one set whose names the selector parser carries, so
each answers its own cascade — the rules that name it, the user-agent box
(`::marker` and `::file-selector-button` inline-blocks, `::cue` and
`::view-transition` blocks, the rest inline), and the originating element's
inheritance; the three host-bound ones apply their rules only on the hosts
they belong to; a colon-prefixed name that names nothing answers an empty
declaration (a word with no colon is the element's own style, as Phase 776
pinned); the script matcher throws for a pseudo-element before anything
else and takes the named ones as selectors that match no element; and
`::highlight(<ident>)` names one highlight per identifier. Where the two
references disagree the answer held is Chromium's. What is left is
`::backdrop`'s off-top-layer reading (Phase 776's ground, where this
phase's probe and that suite's pinned answers disagree) and the
highlight name's case-sensitivity, in the phase's Still open.
