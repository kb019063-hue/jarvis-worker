# Phase 1252 — comments in selector input are parsed and serialized

This takes the comment-handling part of task 853, “An attribute selector keeps
its source quotes.” Phase 891 quotes attribute values, Phase 1047 canonicalizes
their spacing, and Phase 1236 applies CSS Syntax preprocessing. Namespace
resolution and empty-prefix serialization remain separate.

## What was wrong

Selector parsing treated comments inside attribute selectors as unexpected
characters. The stylesheet rule reader also removed comments from the selector
prelude before parsing it, which could join separate identifier tokens and
removed comment-looking text inside quoted attribute values. For example,
`[data-x/**/='v']` should match, while `[data-/*split*/x='v']` is invalid; and
`[data-x='a/*literal*/b']` compares the literal comment text as part of the
attribute value.

CSSOM serializes the parsed selector, not its comments. It drops comments
without turning them into descendant whitespace, retains actual whitespace,
and preserves `/*...*/` inside a quoted value.

## Change

`SelectorParser` now consumes comments between selector tokens, separately
from whitespace. This lets comments occur around attribute names, matchers,
values, flags and brackets while keeping token boundaries: a comment alone
does not create a descendant combinator, and it does not join two identifiers.
The CSSOM selector serializer removes comments from ordinary selector text and
continues to quote and canonicalize parsed attribute selectors.

The stylesheet prelude scanner now distinguishes quoted strings from comments
and passes the raw selector prelude to `SelectorList::parse`; it no longer
strips comments in a way that changes attribute string contents or merges
selector tokens. Selector matching is unchanged except that valid commented
selectors now parse and invalid token sequences stay invalid.

The regression covers direct selector parsing, `querySelectorAll`, `:is()`,
stylesheet `selectorText` and `cssText`, applied style, invalid comments that
split an identifier, actual whitespace after a comment, and comment text inside
an attribute-value string.

## Verification

* `make -j2 suite SUITE=tests/suites/1252-css-comments-in-attribute-selectors.cpp`:
  one suite passed.
* Chromium 158 trial, `WATCH_STATE=/tmp/watch TRY_LOT=build/litebird
  tools/watch/try.sh /tmp/selector-comments`: 12 lines; baseline differed on
  11, changed engine differed on 0; **mended 11, LOST 0**.

## What remains open

Task 853 still has namespace resolution and empty-prefix serialization.
Attribute-name case remains consistent with CSSOM. The existing value serializer
is deliberately not a complete selector serializer; unquoted values and the
reference disagreement over the tested `s` flag remain separate investigations.
