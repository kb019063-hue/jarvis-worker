# Finding 1007 — what the two cascades asked, and what the block held

**Severity:** every rule inside a `@supports` block whose condition does
not hold was read as applied by `getComputedStyle`, while the paint
cascade dropped it — the row's three failing paragraphs answered
`rgb(2, 2, 2)`, `rgb(5, 5, 5)` and `rgb(6, 6, 6)` where Chromium 158
answers `rgb(0, 0, 0)`, so a script styling by feature detection saw
colours no box was painted with. And the block itself was not a rule:
`document.styleSheets[0].cssRules[k]` of such a block was a bare
`CSSStyleRule` with `conditionText` `undefined`, four flattened children
where both references hold one `CSSSupportsRule` (type 12) with the
condition's text.

**Found by:** the landing session on 8 December 2026 against Chromium
158 (row 111 of the table,
`docs/tasks/935-getcomputedstyle-applies-the-rules-of-every-supports-block.md`).
The engine had two parsers for one sheet: `src/css/CssParser.cpp` for the
cascade that paints, which asks `evaluate_supports_condition` while the
sheet is parsed, and `parse_rules` in `src/js/DomStyleBindings.cpp` for
`getComputedStyle` and the CSSOM, which held a `@supports` block's
children as the sheet's own rules and so had nothing to ask.

**What changed:** `parse_rules` gives a `@supports` block a rule of its
own (`SheetRule::Kind::Supports`, condition as written, children inside
it) instead of flattening it; the cascade walk asks the condition before
looking into the block, through `CssParser::supports_condition_holds` —
the evaluator the paint cascade and `CSS.supports` already answer with,
cached per rule because a condition is a fact of the engine rather than
of the window; and the block is exposed as a `CSSSupportsRule` with
`conditionText`, `cssRules`, `insertRule`, `deleteRule` and `cssText`.
`@layer` keeps its flattening (row 8's group-rule model), and one
expectation in `tests/test_suite.cpp` that had encoded the old refusal of
`insertRule('@supports …')` now asserts what both references do.

**And the condition must be a condition:** the landing session's
forty-one-condition page of 10 December lost eight answers to blocks
the parser had kept that both references refuse — `(display: grid) and
(color: red) or (width: 1px)` (`and`/`or` mixed without parentheses),
`(display: grid` (unclosed), `garbage` (a bare identifier) — and to two
declarations `supports_declaration` had refused — `(--x:)`, a custom
property with an empty value, and `mask-repeat`. The grammar walk
(`CssParser::supports_condition_valid`, called where the block is kept
and where `holds` answers) now refuses the first three at parse time —
the block is not in the sheet and `cssRules[1]` is a TypeError, as both
references answer — while keeping `not(display: nonsense)` as the
function it is (kept, answered false) and `((display: grid) and (color:
red))` as the parenthesised chain it is (kept, answered true);
`supports_declaration` takes `--`-prefixed properties whatever their
value and `mask-repeat` with the six values the references take. The
paint and the read still ask one predicate: `holds` is validity and
evaluation together, and the CSSOM keeps what the cascade walks.

A generated page of 420 conditions then lost ten more, and the two
references agreed on every one of them: the open row 922 leniency
**inverts under `not` and `and`** — `(color: nonsense)` and `(width:
nonsense)` must be false for `not (color: nonsense)` to be true — so
`supports_declaration` now parses colours through the engine's own
`CssColor::parse` and lengths through the resolver's grammar; and
`selector()` takes a single complex selector, where a top-level comma
makes a list both references refuse (`selector(div, span)` false,
`selector(:is(div, span))` true). With those, both of the landing
session's pages answer LOST 0.

A third page, generated from the grammar's own productions, then lost
169 answers and mended to LOST 0 as well: the `and`/`or` split takes
whitespace after the operator and no identifier before it (Chromium
reads `(a)and (b)` and throws on `(a) and(b)` from `insertRule`), any
balanced parentheses is a `<supports-in-parens>` the evaluator judges
(`(foo)` kept and false, `not (foo)` true), `not` is read once at the
front so `not not ( … )` and `(a) and not (b)` throw `SyntaxError` from
`insertRule`, `!important` rides in a condition's declaration,
`-webkit-appearance` is a property, `font-tech()`/`font-format()` are
grammar productions answered against the engine's lists, and a
calculation that does not parse is not a length.

**Measured:** the row's four-block probe re-run against Chromium 158 and
jsdom 31 through the pinned reference runners — sixteen answers (four
colours, `cssRules.length`, each `type`, each `conditionText`, the
serialized `cssText`, the child count) identical in all three engines,
where before the phase the engine read all four blocks as applied and
had no `conditionText`. A `@media`/`@supports` nesting asks both
conditions; a `@layer` guard holds; a script's insert, child-insert and
delete were each measured on both references before being pinned by
`tests/suites/1007-getcomputedstyle-asks-the-supports-condition.cpp`.
The landing session's page through `tools/watch/try.sh`: **258 answers,
182 with Chromium 158, none lost** (the eight still differing are
row 922's `supports_declaration` leniency, where main is wrong too).
`make test` 939/939; js-conformance 1154/1158; verify-bytecode 950/950
agree and 31/31 refused; dom-conformance 678/678; WPT 9570/9824 with 0
unlisted; URL 1188/1188; XML 1718/1718; HTML 1973/1973;
reference-diff 0/293 boxes; reftests ledger exact (140 pairs); the six
computed lanes 0 disagreements; `check_docs`, `check_numbers`,
`check_suites` 0 failures.
