# Malformed media queries do not match

**Phase 924, finding 924.** Malformed single-query syntax such as `screen and`, `not not screen`, `screen screen`, and `screen or print` was treated as a matching query by `matchMedia`; the stylesheet and `@media` paths also had separate string evaluators. Negation could turn malformed input into a match.

## What changed

`CssParser::parse_single_media_query` validates modifiers, media-type prefixes, feature separators, empty/unclosed feature expressions, and malformed values for supported size and orientation features. It stores syntax invalidity separately from a valid-but-false unknown media type, so invalid input stays false even under `not`, while `not bogus` remains valid and true. The list parser preserves valid comma alternatives. `matchMedia`, stylesheet media, and `@media` evaluation now use this parser and the `MediaQuery` evaluator.

Canonical `MediaList` serialization and empty comma-list alternatives are not part of this change. Invalid feature values also remain open.

## Verification

- `make -j2 all` — **Build complete: `build/litebird`**.
- `make -j2 suite SUITE=tests/suites/924-malformed-media-query-is-not-all.cpp` — **1 suite passed**. The suite covers malformed input under negation, valid media types/features/conjunctions/list alternatives, and matching behavior in `matchMedia`, stylesheet `media`, and `@media`.
- `make -j2 test` — **all 889 engine test suites passed; 114/114 cross-origin checks passed**.
