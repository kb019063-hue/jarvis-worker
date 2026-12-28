# Phase 674 — keyword grammars reach stylesheet parsing

Task: a stylesheet declaration did not use the keyword grammar already used by `CSSStyleDeclaration`. Finding 674.

## 1. What was wrong

Phase 235 added `ValueKind::Keyword` rules to `property_rules()` so CSSOM writes such as `el.style.setProperty("table-layout", "bogus")` are refused. The general `CssParser` kept invalid declarations, however, and the layout cascade interpreted some of them as initial values. For example, `table-layout: fixed; table-layout: bogus` ended up as `auto`: the second, invalid declaration reset the first. The script-facing parser for live stylesheet rules was a second path with the same grammar gap.

## 2. What changed

The keyword-only value lists now live behind `css_keyword_value_is_valid`, shared by the stylesheet parser and the CSSOM bindings. `CssParser` drops invalid keyword declarations from style rules and keyframes before the cascade sees them, and uses the same check for `@supports` declarations. The CSSOM's parser for live style and keyframe rules filters them through that shared check too. CSS-wide keywords and `var()` remain deferred to cascade resolution. Mixed and compound grammars, such as numeric `font-weight` values and `will-change` lists, continue through their dedicated value handlers rather than being treated as keyword-only.

## 3. How it was verified

The new suite checks a valid/invalid pair for each of the 48 keyword-only properties, CSS-wide and `var()` deferral, keyframes, `@supports`, the layout cascade's `table-layout` precedence, and the CSSOM view of a `<style>` rule.

```
make -j2 suite SUITE=tests/suites/674-stylesheet-declaration-property-grammar.cpp
one_suite: 1 suite(s) passed

make -j2 asan-suite SUITE=tests/suites/674-stylesheet-declaration-property-grammar.cpp
one_suite: 1 suite(s) passed

make -j2 test
All 698 engine test suites passed successfully!
Cross-origin Window/Location and MessageChannel suite: 114 checks, 0 failure(s).

make conformance
DOM tree-construction conformance: 1973/1973 (100.0%)

make js-conformance
JS conformance, full corpus: 1153/1158 (99.6%)

make dom-conformance
DOM conformance, full corpus: 678/678 (100.0%)

make url-conformance
URL conformance, total: 1188/1188 (100.0%)

make xml-conformance
XML conformance (W3C suite): 1718/1718 (100.0%)

make wpt
Web Platform Tests: 9570/9824 subtests pass in 190 files; 254 fail as listed, 0 fail and are not listed

make diff-trees
Four sets of 1500 random trees: 0 differences from corrected parse5

make diff-xml
4000 documents: 0 DIFFER; XML round trip: 3000/3000 trees unchanged

make fuzz
400 mutations, pipeline fuzz, XML fuzz, 2400 media cases, CSS color inputs and Brotli mutations: 0 findings

make render-conformance
Render reftests: 73/75 pages match; 41/41 additional pages match
Canvas toDataURL: 45016/45016 checks agree
```

`python3 tools/ci/check_suites.py` also passed: all 308 standalone suites are in their own files, and the new suite follows the documented form.

## 4. What is still open

No remaining work for the keyword-only grammars covered by this task. Other CSS value grammars remain with their existing property-specific handlers; this phase does not add general validation for non-keyword or compound grammars.
