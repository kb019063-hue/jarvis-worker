# Finding 1176 — CSSGroupingRule's members were copied onto subclasses

Status: **fixed in Phase 1176**. `CSSGroupingRule` existed as an interface but
its prototype was empty. Its four rule-list members (`cssRules`, `rules`,
`insertRule`, `deleteRule`) were instead installed on selected concrete rule
interfaces. `CSSStyleRule` had only its own `cssRules` getter. That was not the
CSSOM/Web IDL inheritance shape: the concrete grouping rules inherit a common
`CSSGroupingRule` prototype.

The discrepancy is visible in script. Before the fix,
`CSSGroupingRule.prototype.insertRule` was absent, and a media rule's methods
were owned by `CSSMediaRule.prototype` rather than inherited from the common
parent. This also duplicated the implementation of group-list operations and
left style rules with an incomplete grouping-rule interface.

Phase 1176 installs the members once on `CSSGroupingRule`, and makes style,
media and supports rules inherit from it. Container and layer-block rules
already used that parent; their own copies were removed. The suite checks the
prototype chain for all five concrete interfaces, method identity with the
shared prototype, and that inherited insert/delete calls still update their
own child lists.

Verification: `make -j2 suite
SUITE=tests/suites/1176-css-grouping-rule-inheritance.cpp` — 1 suite passed.
