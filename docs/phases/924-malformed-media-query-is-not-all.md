# Malformed media queries do not match

**Phase 924, finding 924.** Malformed single-query syntax such as `screen and`, `not not screen`, `screen screen`, and `screen or print` was treated as a matching query by `matchMedia`; the stylesheet and `@media` paths also had separate string evaluators. Negation could turn malformed input into a match.

## What changed

`CssParser::parse_single_media_query` validates modifiers, media-type prefixes, feature separators, and malformed supported size/orientation values. Syntax invalidity stays false under `not`, while valid unknown media types such as `not bogus` remain negatable. It preserves parenthesized `or` conditions, rejects `or` in a media-type prefix and ungrouped mixtures of `and` and `or`, and evaluates ranges for width, height, device dimensions, aspect ratio, and resolution (including simple `calc()` lengths and negative bounds). Unsupported features and unsupported values for the supported preference/input features evaluate false. `matchMedia` and stylesheet media share this evaluator; the CSSOM `@media` path also rejects an unclosed parenthesis in its prelude, while the query API's EOF recovery remains available to `matchMedia` and a media attribute.

Canonical `MediaList` serialization and empty comma-list alternatives remain out of scope. Broader media feature/value coverage remains open.

## Verification

- `make -j2 all` — **Build complete: `build/litebird`**.
- `make -j2 suite SUITE=tests/suites/924-malformed-media-query-is-not-all.cpp` — **1 suite passed**. The suite covers malformed input under negation, valid media types/features/conjunctions/list alternatives, and matching behavior in `matchMedia`, stylesheet `media`, and `@media`.
- `make -j2 test` — **all 915 engine test suites passed; 114/114 cross-origin checks passed** on the merged tree.
- `make conformance`, `make dom-conformance`, `make url-conformance`, and `make xml-conformance` — **1973/1973, 678/678, 1188/1188, and 1718/1718**, respectively. JS conformance was **1154/1158**, with 0 crashes/timeouts and the 90/90 everyday probe; the four listed failures remain existing corpus gaps.
- `make wpt` — **9570/9824** subtests passed; the 254 failures were all in existing listed categories, with 0 unlisted failures. `make diff-trees` matched corrected parse5 on 1,500 random pages in each of four modes; `make diff-xml` had 0 differences across 4,000 documents and 3,000/3,000 XML round trips.
- `tools/watch/try.sh` on 28 representative media queries (including the nine browser regressions from the landing feedback), checking `matchMedia`, media attributes, `@media` computed styles, and paint — **0 lost lines/cases** against Chromium 158. The trial also reproduced expected query-API EOF recovery versus the stricter `@media` prelude behavior.
- `make fuzz` could not run because `build-asan/litebird` is absent. Repository rules forbid building with `make asan` in this sandbox; CI owns that job.
