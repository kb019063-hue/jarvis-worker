# Malformed media queries do not match

**Phase 924, finding 924.** Malformed single-query syntax such as `screen and`, `not not screen`, `screen screen`, and `screen or print` was treated as a matching query by `matchMedia`; the stylesheet and `@media` paths also had separate string evaluators. Negation could turn malformed input into a match.

## What changed

`CssParser::parse_single_media_query` validates modifiers, media-type prefixes, feature separators, and malformed supported size/orientation values. Syntax invalidity stays false under `not`, while valid unknown media types such as `not bogus` remain negatable. It preserves parenthesized `or` conditions, rejects `or` in a media-type prefix and ungrouped mixtures of `and` and `or`, and evaluates ranges for width, height, device dimensions, aspect ratio, and resolution (including CSS math, viewport-relative lengths, and negative bounds). Nested `not` conditions are represented as conjunctions. Unsupported features and values carry the MQ unknown result: `not` alone does not match, a false type/feature still dominates them in an `and`, and a true `or` sibling still matches. Recognized features use the default screen environment. `matchMedia`, sheet media attributes, and `@media` computed styles evaluate against the document's viewport (800 by 600 by default). The CSSOM `@media` path also rejects an unclosed parenthesis in its prelude, while the query API's EOF recovery remains available to `matchMedia` and a media attribute.

Canonical `MediaList` serialization and empty comma-list alternatives remain out of scope. Broader media feature/value coverage remains open.

## Verification

- `make -j2 all` — **Build complete: `build/litebird`**.
- `make -j2 suite SUITE=tests/suites/924-malformed-media-query-is-not-all.cpp` — **1 suite passed**. The suite covers malformed input under negation, valid media types/features/conjunctions/list alternatives, and matching behavior in `matchMedia`, stylesheet `media`, and `@media`.
- `make -j2 test` — **all 915 engine test suites passed; 114/114 cross-origin checks passed** on the PR tree (based on `main` through #961).
- `make conformance`, `make dom-conformance`, `make url-conformance`, and `make xml-conformance` — **1973/1973, 678/678, 1188/1188, and 1718/1718**, respectively. JS conformance was **1154/1158**, with 0 crashes/timeouts and the 90/90 everyday probe; the four listed failures remain existing corpus gaps.
- `make wpt` — **9570/9824** subtests passed; the 254 failures were all in existing listed categories, with 0 unlisted failures. `make diff-trees` matched corrected parse5 on 1,500 random pages in each of four modes; `make diff-xml` had 0 differences across 4,000 documents and 3,000/3,000 XML round trips.
- Chromium 158 regression trial on 71 queries from the returned-PR findings, checking `matchMedia`, media attributes, `@media` computed styles, and paint against current `main` at `879df67e`: **71/71 cases browser-aligned on the PR tree, 0 lost**. The browser comparison reports `main` wrong on 68 of 213 query/style lines and 20 of 71 paint lines; the PR tree differs on 0 lines in either group. This includes the nine earlier browser regressions and the 15 `getComputedStyle` false cases.
- `make fuzz` could not run because `build-asan/litebird` is absent. Repository rules forbid building with `make asan` in this sandbox; CI owns that job.

## Recheck after reconciling `main`

Lander reported that the PR was not taken while conflicted and asked for `main` to be merged before another CI run. The branch now carries `main` at `c28f7f49`. In the overlap, `matchMedia` and media attributes retain the newer Phase 949 feature evaluator, with the parsed query's syntax-invalid result gating malformed alternatives; `@media` continues through the shared `CssParser` representation. The document viewport remains explicit across all three readers. The `screen and not (monochrome)` form is parsed as a negated feature operand, and the Phase 949 test pins its historical 1024×768 scenario explicitly while Phase 924 keeps the 800×600 default and resized-viewport coverage.

- `make -j2 all` — build passed.
- Phase 924 and Phase 949 focused suites — passed.
- `make -j2 test` — all **980** engine suites passed, plus **114/114** cross-origin checks.
- `check_docs.py --base FETCH_HEAD`, `check_numbers.py`, `check_pr.py --self-test` (**309/309**), and `git diff --check` — passed.
- `make conformance`, `make js-conformance`, `make dom-conformance`, `make url-conformance`, `make xml-conformance`, and `make wpt` — completed successfully; HTML **1973/1973**, JS **1154/1158** (90/90 everyday probe), DOM **678/678**, URL **1188/1188**, XML **1718/1718**, and WPT **9570/9824**. WPT's 254 failures remain in the existing listed categories, with 0 unlisted failures.

## Recheck after Lander's 11 December return

Merged the then-current `main` at `c215a2e8` and restored `docs/tasks/1023-a-mapped-arguments-object-is-an-array-to-json-stringify.md` byte-for-byte from that base. Lander's generated `mq` page checks 1,175 queries through `matchMedia`, stylesheet media, `@media`, and `MediaList`; it found 67 lost lines. The parser/evaluator changes now carry unknown feature answers as three-valued results, preserve valid nested groups and the range-form single-number ratio, and align the recognized feature values with the window evaluator. The 67 cases are recovered; the full page now reports **9,402 answer lines, 817 mended, 0 lost** against Chromium 158. Serialization-only `MediaList` differences remain out of scope.

- Focused Phase 924 and Phase 949 suites passed; `make -j2 test` passed all **981 engine suites** and **114/114** cross-origin checks.
- `make -j2 all`, `python3 tools/ci/check_docs.py --base origin/main`, `python3 tools/ci/check_suites.py`, and `git diff --check origin/main` passed.
