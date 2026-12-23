# A nested at-rule in a style rule is dropped with its block

**Fixed in Phase 1322** ([phase](../phases/1322-a-nested-at-rule-in-a-style-rule-applies.md),
[finding](../findings/1322-a-nested-at-rule-in-a-style-rule-is-dropped-with-its-block.md)):
`@media`, `@supports` and `@container` written inside a style rule apply what
they hold — their declarations on the rule that holds them, their nested rules
within it, and a run of declarations after one is a declarations rule of its
own, so source order decides a tie. Both cascades ask the condition; `cssRules`
still counts the holding rule alone. The trial against Chromium 158.0.0 reads
`mended 13, LOST 0` over 18 lines, and the suite of the phase asks both paths.

Nested style rules were fixed in Phase 1120 ([phase](docs/phases/1120-nested-style-rules-are-rules.md),
[finding](docs/findings/1120-nested-style-rules-are-rules.md)); this file
recorded what it left, the at-rule case. As it stood:

Nested style rules (CSS Nesting) work. A rule written inside a style rule is
its own rule, selecting within the one that holds it, so `width`, `min-width`
and `max-width` apply to the nested element as they do in a plain rule. Before
that change the nested block was read as declarations of the enclosing rule:
`.p { width: 40px; height: 40px; .c { width: 10px; height: 10px; background:
red } }` painted a red 40 by 10 box for `.p` and nothing for `.c`, and the
nested `width`, `min-width` and `max-width` were lost. The layout parser and the
script-facing cascade (`getComputedStyle`, `cssRules`) each read rule blocks,
and both had the gap, so both now split nested rules out of the block.

What works now: the bare form (`.c` inside `.p` is `:is(.p) .c`), the `&` forms
(`&.r`, `.c &`), selector lists after a nesting, rules nested in a nested rule,
and declarations after a nested rule. Measured: the nested page paints the same
as the same rules written flat.

**What that left, measured and now fixed:** an at-rule written inside a style
rule. `@media`, `@supports` and `@container` nested in a rule were dropped
with their block, and their declarations did not apply. Measured: `.p {
width: 40px; height: 40px; @media (min-width: 1px) { .c { ... red } } }`
painted no child, and `@media (min-width: 1px) { background: blue }` nested in
`.p` painted no blue. Phase 1322's trial mends all thirteen such lines of
`/tmp/w1322/p1322` with nothing lost.

**Limit:** nested style rules are resolved to 64 levels (`kMaxNestedRuleDepth`). A
block nested deeper is skipped whole, so a page nested 65 deep loses its deeper
rules. The cap is there because each unresolved level copied the whole parent
selector: 4,000 unclosed `a {` took 34 s, and now take 0.04 s.

**Still open (separate task, not part of this pull request):** a custom property
whose value holds braces, `--x: { a: b };`, ends the enclosing rule early in the
layout parser. On a plain rule `.p { --x: { a: b }; width: 40px; height: 40px;
background: blue }` paints nothing for `.p`, with or without nesting. The
script-facing parser reads the same rule correctly, so `getComputedStyle` reports
`width` 800px and a blue background where layout drew nothing: the two cascades
disagree. Its fix belongs in layout's `parse_declaration` and gets its own task
and pull request.

## Files

- `src/css/CssParser.cpp`: `nested_rule_open_brace` (skips white space and
  comments before the `--` test), `matching_close_brace`, `declaration_end` and
  `resolve_nested_selector_list` (free functions), `CssParser::parse_rule_body`,
  and the stylesheet loop that emits a nested rule after the rule that holds it.
- `include/litebird/css/CssParser.hpp`: the declarations of those functions.
- `src/js/DomStyleBindings.cpp`: `split_nested_style_rules`, called by the CSSOM
  parser, so `getComputedStyle` reads the same rules as layout. Its nested rules
  go into `SheetRule::nested`, not into the sheet's `cssRules`; declarations after
  the first nested rule go into `SheetRule::late_declarations`, not `style`. The
  cascade reads both lists, and the nested rules, on their own selectors.
- `tests/suites/1120-nested-style-rule-applies-to-its-selector.cpp`: the suite.

## Described in

- [ROADMAP.md](../../ROADMAP.md) row 14, Selectors level 4, which lists this gap.

## Note

The layout parser was fixed first. The `getComputedStyle` values for
`min-width` and `max-width` stayed `auto` and `none` until the script-facing
parser was fixed as well, though layout already applied them. The suite checks
both paths, so a fix to one alone fails it.
