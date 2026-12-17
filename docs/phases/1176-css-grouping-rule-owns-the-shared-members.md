# Phase 1176 — CSSGroupingRule owns the shared members

This takes one open part of [Task 853](../tasks/853-a-group-rule-is-serialised-on-one-line.md):
the location of group-rule members on the CSSOM interface prototypes.

## What was wrong

The engine registered `CSSGroupingRule` without members. Its `cssRules`,
`insertRule` and `deleteRule` implementations instead lived on individual
concrete prototypes (`CSSMediaRule`, `CSSSupportsRule`, `CSSContainerRule` and
`CSSLayerBlockRule`). That did not match Chromium 158: the media, supports,
container and layer-block rule objects inherit the shared members, with
condition-bearing rules going through `CSSConditionRule`.

There are two important exceptions in the reference browser. `CSSStyleRule`
is not an instance of `CSSGroupingRule`: it directly inherits from `CSSRule`
and has its own `cssRules`, `insertRule` and `deleteRule` members. Also,
`CSSGroupingRule` has no `rules` alias. The previous binding installed that
non-standard alias on each grouped rule.

The condition-bearing interfaces had another concrete-only member:
`conditionText`. Chromium puts it on `CSSConditionRule.prototype`, which is
between `CSSGroupingRule` and `CSSMediaRule`, `CSSSupportsRule` and
`CSSContainerRule`.

## What changed

`CSSGroupingRule` now owns `cssRules`, `insertRule` and `deleteRule`. The
media, supports and container interfaces inherit through a new
`CSSConditionRule` interface, whose shared `conditionText` getter selects the
condition text from the receiver's rule. `CSSLayerBlockRule` inherits directly
from `CSSGroupingRule`.

`CSSStyleRule` remains directly under `CSSRule`, with its browser-specific
child-list operations installed on its own prototype. The duplicate group
operations were removed from the condition and layer-block prototypes, and
the non-standard `rules` alias was removed.

The new suite checks prototype relationships, own-member placement, instance
membership and method identity for style, media, supports, container and layer
rules, then uses the inherited group methods to insert and delete children.

## Browser trial

`tools/watch/try.sh /tmp/1176-group/prototypes` compared 69 lines on the
prototype and method surfaces for these five rule kinds. Chromium 158 differed
from `main` on 44; this head matched all 69 lines, mending 44 with **0 lost**.
The page directly tested the browser's non-obvious `CSSStyleRule` exception
and the intermediate `CSSConditionRule` prototype.

## Verification

- `make -j2 suite SUITE=tests/suites/1176-css-grouping-rule-inheritance.cpp` —
  1 suite passed.
- `python3 tools/ci/one_suite.py build/test_suite tests/suites/1109-a-group-rule-is-a-rule-of-its-own.cpp tests/suites/928-misplaced-import-errors.cpp tests/suites/1121-a-sheets-import-rule.cpp tests/suites/1176-css-grouping-rule-inheritance.cpp` —
  4 suites passed.
- `make -j2 test` — all 1,057 engine suites passed; the cross-origin suite
  reported 114 checks, 0 failures.
- `make diff-rules` — 7,706 graded answers, 0 disagreements; ledger exact.
- `make diff-rules-mutation` — 177 cases perturbed; 163 moved and 14 moved
  nothing; mutation control passed.
- `make diff-declarations` — 5,937 graded answers, 0 disagreements; ledger
  exact.
- `make -j1 asan-suite SUITE=tests/suites/1176-css-grouping-rule-inheritance.cpp` —
  1 suite passed under ASan/UBSan.
- `python3 tools/ci/check_docs.py --base origin/main` and
  `python3 tools/ci/check_suites.py` — both passed.

## Still open

The other Task 853 gaps remain: layer cascade ordering, evaluating
`@supports` conditions, making `CSSLayerStatementRule.nameList` a frozen
`ObservableArray`, canonicalizing all `@keyframes` names, and normalizing a
`CSSMediaRule` condition's serialization. This phase changes prototype
ownership and condition-member inheritance only.
