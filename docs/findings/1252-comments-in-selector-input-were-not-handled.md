# Finding 1252 — comments in selector input were not handled as CSS comments

The selector parser rejected comments inside attribute selectors. The stylesheet
rule reader stripped comments before parsing selector text, joining tokens in
invalid selectors and removing `/*...*/` from quoted attribute values. Its
serializer also retained comments in selector text instead of serializing the
parsed selector.

Phase 1252 makes comment skipping distinct from whitespace in selector parsing,
passes the unmodified selector prelude from stylesheet parsing, protects quoted
strings, and drops comments in CSSOM selector serialization. The suite checks
matching, invalid token boundaries, comments inside and outside attribute-value
strings, and stylesheet serialization.

Chromium 158 trial: baseline disagreed on 11 of 12 lines; the changed engine
agreed on all 12, mended 11, and lost 0. See
[Phase 1252](../phases/1252-css-comments-in-selector-input.md).

Namespace resolution and empty-prefix serialization remain open in
[task 853](../tasks/853-an-attribute-selector-keeps-its-source-quotes.md).
