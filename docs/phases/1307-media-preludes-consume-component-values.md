# Phase 1307: media preludes consume component values

Task: [868, the unclosed `@media` rule](../tasks/868-matchmedia-and-a-sheets-media-drop-not.md).
[Finding 1307](../findings/1307-the-media-prelude-stopped-inside-a-group.md).

## Change

The CSSOM rule reader now consumes balanced `()`, `[]`, and inner `{}`
component values while reading an `@media` prelude. Strings, comments and
escaped characters do not open or close a group. A `{` or `;` only ends the
at-rule's prelude at its top level. An unclosed group consumes to EOF, so the
reader cannot invent an `@media` block from its contents; after a group does
close, the next top-level block or semicolon is processed normally. This is
scoped to media at-rules: other at-rules' readers are not changed.
`insertRule` uses the same rule reader and rejects the resulting absence of a
rule. The `matchMedia` string parser remains distinct and can still close an
EOF-terminated query group for serialization.

## Measurements

`tests/dom/1307-media-prelude.{html,js}` asks Chromium 158 and the engine 40
preludes, each for sheet length, first `cssText`, computed color and
`insertRule`'s result and length: **200 readings**, 85 differed on main, 15
with this change, **70 mended, LOST 0** (`tools/watch/try.sh`). They cover
parentheses, brackets, functions, nested braces, strings, comments, escapes,
recovery after a closing group or semicolon, subsequent rules, nested group
rules, and an EOF-closed block. The focused C++ suite checks rule counts and
`insertRule` against those browser answers.

The 15 remaining differences are outside this slice: three media-prelude
serializations, and six `insertRule` cases (two readings apiece) whose
pre-existing outer-rule scanner stops at inner braces or nested at-rules.
The independent paint parser's broader bracket, escape, and nested-block
recovery has not been brought into alignment here.

## Checks

- Focused suite `make -j2 suite SUITE=tests/suites/1307-media-prelude-component-values.cpp`: passed.
- The full verification and sanitizer results are recorded on the pull request.
