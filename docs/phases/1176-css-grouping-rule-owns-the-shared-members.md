# Phase 1176 — CSSGroupingRule owns the shared members

This takes one open part of [Task 853](../tasks/853-a-group-rule-is-serialised-on-one-line.md):
CSSOM's `CSSGroupingRule` members were copied onto concrete rule interfaces,
where the specification and the browser put them on the shared prototype.

## What was wrong

`CSSGroupingRule` was registered with no members. The `cssRules`, `rules`,
`insertRule` and `deleteRule` bindings were attached separately to
`CSSMediaRule`, `CSSSupportsRule`, `CSSContainerRule` and `CSSLayerBlockRule`;
`CSSStyleRule` supplied just its own `cssRules`. As a result, the members did
not belong to `CSSGroupingRule.prototype`, and the concrete interfaces had
separate implementations rather than inheriting one shared set.

CSSOM makes `CSSStyleRule`, `CSSMediaRule`, `CSSSupportsRule`,
`CSSContainerRule` and `CSSLayerBlockRule` grouping rules. The Web IDL
inheritance puts the rule-list members on `CSSGroupingRule.prototype` and gives
each concrete interface that common parent. This is observable both through
prototype inspection and through equality of each rule's methods with the
shared methods.

## What changed

`CSSGroupingRule` now installs `cssRules`, its `rules` alias, `insertRule` and
`deleteRule`. `CSSStyleRule`, `CSSMediaRule` and `CSSSupportsRule` now inherit
from `CSSGroupingRule`; `CSSContainerRule` and `CSSLayerBlockRule` already had
that parent. The per-interface copies were removed, and `CSSStyleRule`'s
standalone `cssRules` getter now comes from the shared prototype too.

The underlying rule-list operations are unchanged: they use the receiver's
child list, update the same stylesheet state, and preserve the existing index,
syntax and nested-import errors. The new suite checks the prototype chain of
all five interfaces, that the shared members are defined on the parent and
inherited by each representative rule, and that inherited insertion/deletion
still changes the concrete rule's child list.

## Verification

- `make -j2 suite SUITE=tests/suites/1176-css-grouping-rule-inheritance.cpp` —
  1 suite passed.
- Focused existing group-rule and CSSOM rule suites are run alongside this
  change; the full engine suite and documentation shape checks are required
  before the final push.

## Still open

The other Task 853 gaps remain: layer cascade ordering, evaluating
`@supports` conditions, making `CSSLayerStatementRule.nameList` a frozen
`ObservableArray`, canonicalizing all `@keyframes` names, and normalizing a
`CSSMediaRule` condition's serialization. This phase changes only the shared
prototype ownership of grouping-rule members.
