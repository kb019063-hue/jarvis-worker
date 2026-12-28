# A keyword CSS property checks its grammar since Phase 235

**Done in Phase 674** ([phase](../phases/674-keyword-grammars-in-stylesheets.md), [finding](../findings/674-stylesheet-keyword-values-bypassed-the-shared-grammar.md)): CSSOM and stylesheet/keyframe parsing share keyword validation; invalid declarations are dropped before cascade.

**Still open:** none.

## Files

`src/js/DomStyleBindings.cpp`, `src/css/CssParser.cpp`, `include/litebird/css/CssParser.hpp`, `tests/suites/674-stylesheet-declaration-property-grammar.cpp`

## Described in

Phase 674 and finding 674 (linked above).

## Note

48 keyword-only grammars; tests cover cascade, keyframes and `@supports`.
