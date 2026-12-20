# Phase 1264 — attribute selector namespace resolution

This finishes the namespace-resolution part of task 853 after Phase 1252's
comment handling. It is scoped to namespace qualifiers on attribute selectors
and CSSOM serialization of an explicit empty namespace prefix.

## What was wrong

`SelectorList` resolved declared prefixes for type selectors, but the attribute
selector parser only distinguished `*|name` from an unprefixed attribute.
It rejected a declared prefix such as `[xlink|href]`; the matcher also had no
namespace URI to compare. CSSOM serialization retained the explicit empty
prefix in `[|href]`, although the measured reference output is `[href]`.

## Change

`AttributePart` now retains the namespace form and, for a declared prefix, its
resolved namespace URI. Attribute selectors with an undeclared prefix remain
invalid. Matching compares expanded attribute names for a resolved URI;
`[*|name]` still matches across namespaces, while `[name]` and `[|name]` match
only attributes in no namespace. The stylesheet's default namespace does not
become an attribute-name namespace.

The selector-text serializer drops the explicit empty prefix while preserving
named and wildcard prefixes. Attribute value quoting and matching semantics
remain unchanged. The existing namespace map is used for stylesheet rules and
for `CSSStyleRule.selectorText` writes.

The regression covers valid and undeclared prefixes, CSSOM output for named
and empty prefixes, and cascade matching of SVG `xlink:href`, no-namespace
`href`, and wildcard namespace selectors.

The earlier Phase 891 suite's expected serialization was updated as well: an
explicit empty prefix now serializes without the prefix, while wildcard and
named prefixes remain intact.

## Verification

* `make -j2 suite SUITE=tests/suites/1264-attribute-selector-namespace-resolution.cpp`:
  1 focused suite passed. `make -j2 suite
  SUITE=tests/suites/891-attribute-selector-serialization.cpp`: 1 suite passed.
  `make -j2 asan-suite
  SUITE=tests/suites/1264-attribute-selector-namespace-resolution.cpp`: 1 suite
  passed under ASan/UBSan.
* `make -j2 all && make -j2 test`: all 1,122 engine suites and 114
  cross-origin checks passed.
* `make diff-rules`: 200 cases, 7,706 graded answers, 0 disagreements,
  unanswered answers or refusals; ledger unchanged.
* `make conformance`: URL parsing and setters, 1,188/1,188.
  `make js-conformance`: 1,154/1,158. `make dom-conformance`: 678/678.
  `make url-conformance`: 1,188/1,188. `make xml-conformance`:
  1,718/1,718.
* `make wpt`: 9,570/9,824 passed; 254 listed failures and 0 unlisted.
  `make diff-trees`: 6,000 random HTML tree comparisons agreed with corrected
  parse5.
* `make diff-xml`: 4,000 documents, 3,958 agreements, 0 differences;
  round trip 3,000/3,000 trees identical.
* `make fuzz`: all reported campaigns completed with 0 findings, including
  400 mutations, 400 pipeline runs, 2,400 media mutations, 5,009 CSS Color
  inputs, Brotli verification/mutations and network fuzz.
* Chromium 158 trial, `WATCH_STATE=/tmp/1264-watch
  TRY_LOT=build/litebird tools/watch/try.sh /tmp/selector-namespaces`:
  9 lines; baseline differed on 9, changed engine differed on 0; **mended 9,
  LOST 0**.
* `python3 tools/ci/check_suites.py`,
  `python3 tools/ci/check_docs.py --base origin/main`, and `git diff --check`
  passed.

## What remains open

The selector value serializer is still deliberately incomplete. Chromium and
jsdom disagree on unquoted identifier values and on the tested `s` flag; those
cases need separate investigation before changing their behavior. See
[task 853](../tasks/853-an-attribute-selector-keeps-its-source-quotes.md).
