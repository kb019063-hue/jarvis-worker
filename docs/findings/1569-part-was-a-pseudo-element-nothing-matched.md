# A `::part()` selector parsed and matched nothing

**Finding 1569.** `#host::part(p) { color: blue }` was a valid selector and styled nothing. The
element of the host's shadow tree whose `part` is `p` stayed the colour it had without the rule.

The reason is in the matchers, not the parser: `::part(p)` is read as a pseudo-element with no
cascade of its own (`PseudoPart::kind` is `Never`, and the old selector form refuses every `::`
selector), so `match_selector_impl` and `SelectorList::match` answered no for any element, and the
rule was dropped with it. Its argument was read and then skipped, so the part name was not
available to anything that could have matched it.

The cascade also needs a context the existing ones did not have. A rule of the host's tree that
styles a part of the shadow tree is an outer context to the part's own rules (CSS Scoping 1 §3.3,
which already ranked `:host` rules of the element's own tree): for a normal declaration it wins
whatever the specificity, for `!important` it loses. Measured in Chromium 158, on a page where a
shadow `span.x` has a higher specificity than the outer `#host::part(p)`:

| part | Chromium 158 | engine before | engine after |
| :--- | :--- | :--- | :--- |
| `#host::part(p)` on a `span` of the shadow | blue | black | blue |
| the same, against the shadow's `span.x` (higher specificity) | blue | not measured | blue |
| the shadow's `!important` against the outer normal | orange | not measured | orange |
| `#host3::part(r)` `!important` against the same rule normal | navy | not measured | navy |
| `#host2:part(p)`, one colon | black | black | black |

The fix is in both cascades, which read the same text and had to be changed the same way: the
layout cascade (`StyleResolver::resolve_style`, which paints) and the cascade `getComputedStyle`
reads (`compute_block`, `DomStyleBindings.cpp`). A change to one alone painted nothing, or read
nothing: the first attempt put the block in the light-DOM branch of the author-sheet loop, where
a shadow element never reaches it, and the paint dump showed the parts black while
`getComputedStyle` was right.
