# `exportparts` hands a part to the tree above

**Phase 1652** makes `exportparts` (CSS Shadow Parts §4) count in the cascade. A host's
`exportparts="name: other"` gives the parts of its shadow tree another name in the tree that holds
the host, so `#outer::part(other)` in that tree or in the document styles the element, as it does for
a part the element names itself. Before this phase the cascade knew only the element's own host: a
forwarded name reached no rule, and the element kept the colour it had without it.

The change is in one place per cascade, and both use the same helper:

- `include/litebird/css/ShadowParts.hpp` (new): `shadow_part_levels(element)` gives the element's
  part names level by level. Level 0 is its own `part` names in its host's tree. Each further level
  is the tree that holds the previous host, with the names that host's `exportparts` maps them to,
  up while a tree holds a host and the names still reach it. It also parses the `part` and
  `exportparts` token lists.
- `src/css/StyleResolver.cpp`, the paint and layout cascade: the `::part()` pass runs once per level,
  and each level is an outer context to the element, as before.
- `src/js/DomStyleBindings.cpp`, the cascade `getComputedStyle` reads: the same pass per level, with
  the sheets of each level's tree walked in `outer_parts_mode`.

Nothing else changes. An element without a shadow ancestor, or whose names no `exportparts` forwards,
has one level and runs exactly the pass it ran before.

**How it was verified.** `make suite SUITE=tests/suites/1652-export-parts.cpp` passes: a same-name
export (`exportparts="inner"`) styles the span teal, a wrong alias (`other: outside`) leaves it
black, and a two-hop chain (`q: r` on the outer host, `p: q` on the inner one) styles it orange. The
expected colours are the spec's, not Chromium's, because no browser runs in the sandbox. Before the
change the same page gave black for all three. The full unit run is in the pull request.

**Still open.** The pseudo-class written after `::part()` and the `::part()` of a nested shadow tree
that reaches a host nested in it stay open, as the task file says. Two levels that forward the same
name to two different outer rules are not ordered against each other beyond specificity and source
order; the spec's order between them is not measured here.
