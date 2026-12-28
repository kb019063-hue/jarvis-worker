# 1236 — selector parsing did not preprocess CSS input

`SelectorList::parse` passed source bytes straight to `SelectorParser`, and the
CSSStyleRule serializer ran the same raw text through its lexical scanner.
Consequently neither path applied the CSS Syntax preprocessing rule that
normalizes CRLF, CR and form feed to LF and replaces NULL with U+FFFD. In
particular, a backslash followed by CRLF inside an attribute selector's string
was not recognized as an escaped newline consistently.

Phase 1236 adds a shared preprocessing operation to both the matcher parser and
the CSSOM serializer. The selector source retained by the rule is unchanged;
only the parsed and serialized view uses the preprocessed input.

The dedicated suite passes for CRLF, CR, form feed and NULL, and checks that the
serialized selector still matches and styles the intended element. Existing
Phase 891 and Phase 1047 selector serialization suites also pass.

The remaining selector-canonicalization questions are recorded in
[task 853](../tasks/853-an-attribute-selector-keeps-its-source-quotes.md):
comments within attribute selectors and namespace resolution / empty-prefix
serialization. Attribute-name case is not a known divergence; the engine's
preservation agrees with CSSOM.
