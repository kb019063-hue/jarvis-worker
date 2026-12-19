# Phase 1236 — CSS selector input is preprocessed before parsing

This takes one part of task 853, “An attribute selector keeps its source
quotes”: CSS Syntax preprocessing of selector text. Attribute-value quoting
(Phase 891) and spacing (Phase 1047) remain in place.

## What was wrong

Selectors were parsed directly from their source bytes. CRLF, CR and form feed
were not normalized to LF, and a NULL code point was not replaced by U+FFFD.
An escaped CRLF inside an attribute-value string therefore was not read as a
CSS escaped newline, so selector parsing and CSSOM serialization could not
produce the parsed value consistently.

## Change

`preprocess_selector_text` in `src/dom/Selector.cpp` now applies CSS Syntax's
input preprocessing before both `SelectorList::parse` and the existing
CSSStyleRule selector serializer: CRLF, CR and form feed become LF, while a
NULL code point becomes U+FFFD. The selector stored by CSSOM is not rewritten;
the parsed matcher and the serializer independently consume the same
preprocessed form.

The regression covers CRLF, CR and form-feed escaped newlines, NULL replacement,
selector parsing, CSSStyleRule `selectorText` and `cssText`, `matches()`, and the
applied style rule.

## Verification

* `make -j2 suite SUITE=tests/suites/1236-css-selector-newline-preprocessing.cpp`:
  one suite passed.
* `make -j2 suite SUITE=tests/suites/891-attribute-selector-serialization.cpp`:
  one suite passed.
* `make -j2 suite SUITE=tests/suites/1047-an-attribute-selector-keeps-its-spacing.cpp`:
  one suite passed.

## What remains open

Task 853 still covers canonicalization beyond preprocessing: comments within
attribute selectors and namespace resolution / empty-prefix serialization.
Attribute-name case is not a known divergence (Phase 1047 measured that the
engine preserves it, as CSSOM does). The existing spacing and quoted-value
passes are unchanged. This phase does not claim a complete selector serializer
or a full differential rerun of the rule-list corpus.
