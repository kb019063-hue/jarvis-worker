# Finding 674 — stylesheet keyword values bypassed the shared grammar

Status: **resolved** in Phase 674, [`keyword grammars reach stylesheet parsing`](../phases/674-keyword-grammars-in-stylesheets.md).

## The finding

Phase 235 made `CSSStyleDeclaration` reject invalid values for properties whose grammar is a keyword set. The `CssParser` used for ordinary stylesheets and keyframes did not consult those rules. It retained declarations such as `table-layout: bogus`, leaving the layout cascade to interpret the invalid text itself. Some branches treated an invalid value as the initial value, so a later invalid declaration could undo a valid earlier declaration. The CSSOM's live-sheet parser was another path and needed the same grammar.

## What changed

`css_keyword_value_is_valid` is now the shared source for the keyword-only property sets. Stylesheet rules, keyframes, `@supports`, and CSSOM live-sheet declarations use it before invalid values can affect the cascade or be serialized. CSS-wide keywords and `var()` remain available for cascade-time resolution.

## Verification

The Phase 674 suite checks all 48 keyword-only properties, both stylesheet parsing paths, keyframes, `@supports`, and a regression where `table-layout: bogus` must not replace an earlier `fixed` declaration. `make -j2 test` passed all 698 engine suites and all 114 cross-origin checks; `make conformance` passed 1973/1973; the JS and DOM corpora passed 1153/1158 and 678/678; URL and XML passed 1188/1188 and 1718/1718; WPT passed 9570/9824 with its 254 listed failures; differential tree/XML checks and fuzzing reported zero findings. Full command totals are recorded in the phase write-up.

## What remains open

This finding is closed for keyword-only grammars. Non-keyword, mixed, and compound property grammars remain the responsibility of their existing or future property-specific validators.
