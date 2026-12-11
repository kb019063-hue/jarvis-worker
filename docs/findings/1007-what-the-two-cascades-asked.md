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

**Fourth round, 10–11 December: the tokenizer's own cases.** The next
page was the instruction made literal — every condition run through the
tokenizer's cases: one section per whitespace kind (tab, newline, form
feed, missing space), a comment in every gap, each keyword letter
spelled with `\HH ` and `\c` escapes, three bracket kinds with the
wrong thing glued to each, four doors apiece. Its 1,569 answers mend to
**LOST 0** (797 mended), `conditionText` and insert pairs included. It
found four things. `\d` is a hex escape — `an\d (foo)` is the function
`an<CR>(foo)` — so an identifier's first character now takes what an
escape spelled (a control character or one above 127), where a raw
space still makes `and (foo)` and `selector (div)` not functions and
both references drop them. A comment in a `@media`, `@keyframes` or
`@container` prelude was skipped without a separator, so
`not/**/(foo)` read as the function `not(foo)` — false — while
`conditionText` and `cssText` carry it verbatim (`not/**/(foo)`,
`n\6f t (foo)` as spelled); a comment in a condition is a space
(`n/**/o/**/t (foo)` false) and an escape writes its letters
(`n\6f t (foo)` true). The bracket rules joined them: `url(x/**/y)` is
false by the pairing, `url/**/(x)` true, and `selector(` must wrap the
whole string. The prelude reader's raw comment then broke the rule list
the way the first reading of it should have feared — `/* x */ p { … }`
read the comment as the selector and dropped the rule, 67 answers in
`diff-rules` — so the rule is read from the comment-free text and only
`@supports` keeps the raw one, and the lane is exact again. The page
before it — the landing session's 1,921 conditions — came down from 56
lost to six: `(size: a4)`, `(-webkit-box-flex: 1)` and
`(width: attr(x))`, two doors each, true in Chromium (a registered
page property, a registered `-webkit-` alias, `attr()` in a length)
and false in the engine's `supports_declaration` knowledge. The person
decided them to the browser's list — the precedent of the font-tech
row — so `size` and `-webkit-box-flex` joined the known properties
(where `(bogus: 1)` and `(-webkit-unknown-thing: 1)` stay false in
both) and `attr(` joined the length grammar's function shapes, and the
page's six lost answers are answers again.

**Measured:** the tokenizer page 1,569 answers, none lost; the landing
page 15,375, `mended 7788, LOST 0` — its three held rows decided to
the browser's list above; the earlier pages re-run unchanged (625:
5,007 answers, 2,660 mended, none lost; 2,520: none lost; 258: none
lost). `make test` 939/939 with suite 1007's new pins (the raw
`conditionText`, the insert pairs, the comment and escape sheets, the
three decided rows); the six computed lanes exact — `diff-rules` after
the selector fix — `check_docs`, `check_numbers`, `check_suites` 0
failures.

**Fifth round, 11 December: the independent page's last 31.** Junco's
264-condition page — every atom in twelve forms — kept 31 answers at
the fourth round's head, and each was this engine answering a
declaration the browser knows: `(width: -1px)` (a width takes no
negative length), `(margin: red)` (each margin piece is a length, a
percentage, `auto` or a substitution), `(z-index: 1.5)` (an integer),
`writing-mode` (a property the property list did not hold), and
`selector(:has(:has(a)))` (a `:has()` may not sit inside a `:has()`'s
argument — the selector parser now refuses it where Chromium refuses
it, while `:has(a)`, `:not(:has(a))` and the suite's
`selector(:nonsense)` stay what they were). With those, **both graded
pages answer LOST 0**: the independent page 2,119 answers,
`mended 967` (main's 1,276 differences unchanged), and the landing
session's 625-condition page 5,007 answers, `mended 2660` — its atom
list holds none of the five kinds, so its counts are byte-identical to
the fourth round's and nothing regressed. The 309 differences left on
the independent page are all lines where `main` is wrong too — the
`CSS.supports` stub (row 922) among them — and none is lost. `make
test` 939/939; `diff-selectors` and the six computed lanes exact;
`check_docs`, `check_numbers`, `check_suites` 0 failures.
