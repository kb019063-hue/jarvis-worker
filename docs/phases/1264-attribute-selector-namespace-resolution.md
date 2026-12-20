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

## Verification

* `make -j2 suite SUITE=tests/suites/1264-attribute-selector-namespace-resolution.cpp`:
  1 focused suite passed.
* `make -j2 asan-suite SUITE=tests/suites/1264-attribute-selector-namespace-resolution.cpp`:
  1 focused suite passed under ASan/UBSan.

## What remains open

The selector value serializer is still deliberately incomplete. Chromium and
jsdom disagree on unquoted identifier values and on the tested `s` flag; those
cases need separate investigation before changing their behavior. See
[task 853](../tasks/853-an-attribute-selector-keeps-its-source-quotes.md).
