# Phase 891 — attribute values in CSSStyleRule text

Phase 853 found that a CSSStyleRule kept the author's single quotes: both
Chromium 158 and jsdom 31 write `[data-x="1"]`, while the engine wrote
`[data-x='1']`. This affected `selectorText` and `cssText`.

## Measurement and change

An independent `insertRule` probe of Chromium 158 and jsdom 31 found both
serialize quoted values with double quotes, escaping embedded double quotes and
backslashes, and decoding CSS escapes such as `\41 BC` to `ABC`. Both preserve
a bracket inside a string and serialize attributes nested in `:not()` and
`:is()`. Both also canonicalize `[|lang=fr]` to `[lang=…]`. Contrary to the
Phase 853 task's conjecture, they **disagree** on unquoted identifiers:
Chromium serializes `[data-x=one]` as `[data-x="one"]`, jsdom keeps
`[data-x=one]`. Chromium quotes the identifier with each tested operator and
with the `i` flag. The engine now follows Chromium and CSSOM on the value;
that divergence is not a two-reference ledger improvement. Chromium rejected
the tested `s` flag, while jsdom accepted it. Attribute name case and general
selector formatting differ too and are not addressed here.

The selector text getter now runs a lexical pass over its stored source,
decoding each recognized attribute value with the existing selector parser and
writing a CSS string with double quotes and escaped controls. It skips strings,
comments and escapes outside attributes, and leaves presence selectors and
unrecognized attributes untouched. `cssText` uses the same getter. The stored
selector and parsed matcher are untouched; `selectorText` writes continue to
parse and install the original selector. The lexical pass recognizes wildcard,
empty and named namespace prefixes but does not implement namespace resolution
or canonicalize the prefix. It does not claim to be a complete selector
serializer: whitespace, attribute name casing, namespace syntax, comments
inside attributes, and CSS newline preprocessing remain open.

## Verification

* `make suite SUITE=tests/suites/891-attribute-selector-serialization.cpp`:
  one suite passes, covering escapes, operators, flags, namespaces, unrelated
  strings, nested selectors, `insertRule`, `selectorText` writes, `cssText`,
  query matching and the applied cascade before and after a write.
* `make diff-rules`: 200 cases, 7,718 graded answers, no exclusions,
  unanswered answers or refusals. On this branch's starting main the 870
  disagreements fell to 858: exactly 12 healed selectorText/cssText answers,
  no new disagreements. The original task's 14 includes two unrelated
  group-rule formatting answers. After merging Phase 882, its 812 fell to
  800, the same 12 answers, with no new debt. The ledger was written from
  the measured merged-tree run.
* An outside-corpus `tools/conformance/compare_with_jsdom.py` comparison of
  six stylesheet rules, a selectorText write, and the computed color gave
  2/8 lines equal before and 8/8 after. Identifiers are intentionally excluded
  from that comparison because the references disagree.
