# `::part()` styles a shadow tree's parts from the outer document

A rule of the document written `host::part(name)` is meant to style the element of the host's
shadow tree whose `part` attribute holds `name` (CSS Shadow Parts §3). The selector parses, and
it never matches: a `::part()` is a pseudo-element the cascade has no rule for, so the rule
does nothing, where Chromium 158 paints the part with the rule's declarations.

Measured in Chromium 158 on a page where `#host` has a shadow root with `<span part="label">`
and `#host2` one with `<p part="x">`, and the document says `#host::part(label){color:blue}` and
`#host2::part(x){color:green}`: the span is blue and the paragraph green. The engine leaves both
black. Event retargeting, which the same roadmap rows name, already matches Chromium.

**Done in Phase 1652:** `exportparts`, which hands a part of a nested shadow tree to the outer one under
another name, through any number of hosts ([phase](docs/phases/1652-export-parts-hands-a-part-to-the-tree-above.md),
[finding](docs/findings/1652-a-forwarded-part-was-not-the-one-a-rule-named.md)).

**Still open:** a pseudo-class written after `::part()` (`::part(x):hover` is a state of the part
element, which this engine does not hold, so such a rule is refused rather than asked of the
host); and a `::part()` in a shadow tree's own sheet that reaches a host nested in it.

## Files

`src/dom/Selector.cpp`, `include/litebird/dom/Selector.hpp` (the `::part()` argument and its
matcher), and the cascade: `src/css/StyleResolver.cpp` and `include/litebird/css/StyleResolver.hpp`
(the layout and paint cascade), `src/js/DomStyleBindings.cpp` (the cascade `getComputedStyle` reads).

## Described in

CSS Shadow Parts §3 (`::part()`, `exportparts`), CSS Scoping 1 §3.3 (the tree context of a rule),
ROADMAP.md rows 14 and 30.

## Note

Phase and finding are this task's pull request's number.
