# Phase 905 — `insertRule` closes blocks at EOF

Phase 853 found that `insertRule('p { color: red')` and
`insertRule('@media { p { color: red } }')` each threw `SyntaxError` here,
although Chromium 158 and jsdom 31 accepted both. In the rule-list corpus the
two failures also left the sheet two rules shorter.

## Measurement and change

An independent probe found both references accept `p {`, nested blocks closed
at EOF, `@media{}`, and an empty media query with children; they accept comments
after a rule and ignore braces inside strings and comments. Both reject `p`
without a block, a second top-level rule, a stray closing brace and an unknown
`@mediafoo` at-rule. An empty media list reads as an empty string and serializes
as `@media  {\n…}`; it matches all media.

The single-rule validator now counts braces outside strings and comments, lets
EOF close an opened block, and accepts an empty media query. It still requires
one supported rule, validates the selector, and rejects excess input. The
style-block reader now keeps braces in strings and ignores those in comments,
so its rule matches what the validator consumes. The existing parser and
cascade create and apply the rule; both stylesheet and media-rule insertions
share the validator. This is not a complete CSS rule parser: unsupported
at-rules and general CSS Syntax recovery remain outside this change. The
separate misplaced `@import` error task is still open.

## Verification

* `make suite SUITE=tests/suites/905-insert-rule-eof-and-empty-media.cpp`:
  one suite passes, including cascade effects, nested insertion, empty rules,
  comments, quoted braces, and invalid-rule/index controls. Older tests
  asserting the previous errors were corrected and keep their sheet state.
  The older media suite lacked its `sheet` and `target` variables and was
  silently ending early; it now initializes them, checks that it finishes, and
  expects the group serialization introduced in Phase 882.
* `make diff-rules`: 200 cases, 7,718 graded answers, no exclusions, unanswered
  answers or refusals. On starting main the exact ledger falls from 800 to 200:
  200 EOF answers, 200 empty-media answers, and 200 list lengths healed; no
  new disagreement. After merging main, the updated corpus grades 7,701
  answers and the ledger again falls from 800 to 200, with no new debt.
  The ledger is generated from the measured run.
* An outside-corpus `tools/conformance/compare_with_jsdom.py` page measuring
  insertion, serialization, errors, list length and nested rules gave 0/9
  matching lines before and 9/9 after. Chromium was independently measured
  on the accepted and refused cases described above.
