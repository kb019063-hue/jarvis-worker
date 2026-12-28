# Phase 1517: insertRule consumes nested component values

Task [868](../tasks/868-matchmedia-and-a-sheets-media-drop-not.md), remaining after
Phase 1307. This slice covers the six balanced nested-block `insertRule`
cases; the independent paint parser's broader recovery and three media
serialization differences are not included.

## Measurement

The oracle is Chromium 158 at 800x600. The existing
`tests/dom/1307-media-prelude.{html,js}` trial has 40 preludes and 200
readings: sheet length, first `cssText`, computed colour, and `insertRule`'s
result and rule count. On the claimed baseline, 15 readings differed from
Chromium: three sheet serializations and six `insertRule` cases, two readings
apiece.

The six cases are indices 9, 20, 21, 32, 33 and 34. The first three have a
braced component value in the media prelude. The last three have nested
at-rules and braces in the outer rule. Chromium accepts each as one rule;
the baseline returned `SyntaxError` and left the sheet empty. A focused
probe also captured the browser's serialized first rule. The nested
`@supports` and `@media` cases serialize an empty outer group, while the
other cases retain their media child.

After the scanner change, the same 200 readings have **3 differences**, with
**12 mended and 0 lost**. The six-case probe has **0 differences** in result,
rule count, serialized first rule and computed colour. The three remaining
readings are the pre-existing serialization cases at sheet indices 6, 12 and
13: `calc()` folding, a quoted `(` and comment preservation. They are not
changed by this slice.

## Change

`parse_inserted_rule` in `src/js/DomStyleBindings.cpp` previously counted
only `{` and `}`. A brace in a media prelude could therefore close the outer
rule early, and a brace under an open parenthesis or bracket was treated the
same way. The outer scan now keeps a stack of `(`, `[` and `{` component
values. A semicolon ends a statement only at the top level; a closing brace
under `(` or `[` is a token; and the outer rule ends only when its own `{`
stack entry closes. Strings, comments and escapes retain their existing
shielding, and EOF-closed rule recovery remains in the existing parser.

The later `parse_rules` reader is unchanged. This is deliberately a fix to
the outer `insertRule` scanner, not a rewrite of the independent stylesheet
or paint parsers.

## Regression and scope

`tests/suites/1517-media-prelude-insert-rule-recovery.cpp` contains one
`TEST`. It checks all six cases through `insertRule`, including result, rule
count and the browser's serialized first rule. The existing Phase 1307 suite
also passes.

The independent paint parser's broader bracket, escape and nested-block
recovery remains separate. The three media-prelude serialization differences
remain recorded in Phase 1307 and are not claimed as fixed here.

## Validation

- `make -j2 suite SUITE=media_prelude_insert_rule_nested_blocks`: passed.
- `python3 tools/ci/one_suite.py ./build/test_suite media_prelude_component_values_shield_the_rule_block`: passed.
- `make -j2 test`: all 1,307 engine suites passed; the cross-origin suite ran
  114 checks with 0 failures.
- `python3 tools/ci/check_docs.py --base origin/main`,
  `python3 tools/ci/check_suites.py`, and `make check-numbers`: passed.
- Chromium comparison of the existing 200-reading trial: 15 baseline
  differences, 3 after the change, 12 mended, 0 lost.
