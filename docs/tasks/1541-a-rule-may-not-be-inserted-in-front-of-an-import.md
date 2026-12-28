# A rule may not be inserted in front of an `@import`

**A rule may not be inserted in front of an `@import`**: a style rule, a media
rule, a `@supports`, a `@keyframes`, a `@font-face` or a `@container` asked for
at an index where an `@import` would end up behind it throws
`HierarchyRequestError` and the sheet is left alone; a `@layer` statement and
another `@import` may still precede an import — **Phase 1541**
([phase](../phases/1541-a-rule-may-not-be-inserted-in-front-of-an-import.md),
[finding](../findings/1541-the-import-side-of-the-ordering-was-unchecked.md)).

Still open beneath it: a rule kind the engine cannot parse yet (`@page`,
`@property`, `@counter-style`, `@view-transition`, `@scope`) answers
`SyntaxError` at the same index, where Chromium parses the rule and answers
`HierarchyRequestError`.
