# Malformed media queries do not match

**Phase 924, finding 924.** Malformed single-query syntax such as `screen and`, `not not screen`, `screen screen`, and `screen or print` was treated as a matching query by `matchMedia`; the stylesheet and `@media` paths also had separate string evaluators. Negation could turn malformed input into a match.

## What changed

`CssParser::parse_single_media_query` retains the parsed structure for CSSOM and rejects malformed modifiers, media-type prefixes, and misplaced operators. A single browser-visible tri-state evaluator now answers `matchMedia`, stylesheet media attributes, CSSOM `@media`, and the layout `StyleResolver`; parsed stylesheet queries retain their source text so layout cannot silently use a second, narrower evaluator. Syntax-invalid queries stay false under `not`, while valid unknown media types such as `not bogus` remain negatable. The evaluator preserves grouped `or`, rejects ungrouped mixtures of `and`/`or`, and evaluates range comparisons across viewport/device dimensions, aspect ratio, resolution, colour features, and CSS math values. Unsupported features and values carry the MQ unknown result: `not` alone does not match, a false type/feature still dominates them in an `and`, and a true `or` sibling still matches. Recognized features use the default screen environment and its configured input-device answers. All readers use the document viewport (800 by 600 by default); the CSSOM `@media` path still rejects an unclosed parenthesis in its prelude, while query-API EOF recovery remains available to `matchMedia` and a media attribute.

Canonical `MediaList` serialization and empty comma-list alternatives remain out of scope. Features and value forms beyond the exercised matrices remain open.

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


## Recheck after Lander's 12 December return

Lander's second generated page (`mq2`, 1,738 additional queries) exposed remaining cases beyond the 1,175-query `mq` page. The fix removes the parallel evaluation paths: both query APIs and the layout cascade now consume the same tri-state evaluator, including nested conditions, range features, comment/escape tokenization, and invalid untyped `and not`/`or not` operands. The CSSOM parser keeps responsibility for stylesheet structure and its specific `@media` prelude recovery; evaluation itself is shared.

- `mq`: **9,402 lines; 888 mended; 0 lost** against Chromium 158.
- `mq2`: **13,906 lines; 1,644 mended; 0 lost** against Chromium 158.
- Independent third matrix `mq3`, generated by `python3 tools/watch/gen_mq3.py /tmp/mq3`, contains **34 queries with no overlap** against either `mq` or `mq2`; it covers comment tokenization, nested boolean/range conditions, CSS math, modifiers, unknown values, and list edge cases. Result: **205 lines; 19 mended; 0 lost** against Chromium 158.
Serialization-only `MediaList` differences remain out of scope.

After merging `origin/main` at `96dec67b`, `make -j2 all` passed, the Phase 924 suite passed, and `make -j2 test` passed all **988 engine suites** and **114/114 cross-origin checks**. The CSSOM/layout consistency test checks computed color rather than `offsetLeft`: the latter did not reliably reflect the test's margin in this layout fixture.
