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
- `make -j2 test`: 1,152 suites passed; cross-origin 114 checks, 0 failures.
- `make -j2 conformance js-conformance dom-conformance url-conformance xml-conformance` (each target separately): tree construction 1,973/1,973; JS 1,154/1,158; DOM 678/678; URL 1,188/1,188; XML 1,718/1,718.
- `make -j2 wpt`: 9,570/9,824, 254 listed failures and no unlisted failures.
- `make -j2 diff-trees`: four 1,500-page sets, 0 differences from corrected parse5. `make -j2 diff-xml`: 0 differences, 3,000/3,000 round trips (after installing `lxml`).
- `make -j2 -l1 asan-suite SUITE=tests/suites/1307-media-prelude-component-values.cpp`: passed under ASan/UBSan.
- `make -j1 fuzz`: passed, including 2,400 media cases and network, color and Brotli fuzz.
- `python3 tools/ci/check_suites.py` and `python3 tools/ci/check_docs.py --base origin/main`: passed.
