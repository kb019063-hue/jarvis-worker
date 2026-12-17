# Phase 1007 — getComputedStyle asks the supports condition

Row 111 of the table (`docs/tasks/935-getcomputedstyle-applies-the-rules-of-every-supports-block.md`)
measured on 8 December 2026: twelve paragraphs, each with one rule in an
`@supports` block of its own. What is painted followed the condition; what
`getComputedStyle` read did not — every block's rules were read as applied,
whatever the condition said. Two causes, in the cascade behind
`getComputedStyle` (`src/js/DomStyleBindings.cpp`) rather than in the one
that paints (`src/css/CssParser.cpp`):

1. **The script-facing parser flattened the block.** `parse_rules` held a
   `@supports` block's children as the sheet's own rules — the block itself
   was never a rule, so `cssRules` listed four style rules where Chromium
   lists four `CSSSupportsRule`s, and nothing existed for a `conditionText`
   to hang on.
2. **The cascade never asked.** With the children flattened there was no
   point in the walk at which the condition could be asked, so the read
   applied every block, matching the paint only when the condition happened
   to hold.

## What changed

* `parse_rules` now gives a `@supports` block its own rule
  (`SheetRule::Kind::Supports`, the condition as written in
  `supports_text`, the children as `children`), the way a `@media` block
  already had one. `@layer` keeps its old flattening — its group-rule
  object model is another row's.
* The cascade walk asks the condition before looking into the block,
  through the same evaluator the paint cascade asked when the sheet was
  parsed and `CSS.supports` asks (`CssParser::supports_condition_holds`,
  newly public in `include/litebird/css/CssParser.hpp`). The answer is a
  fact of the engine rather than of the window, so it is asked once per
  rule and kept (`cached_supports`). What is read and what is painted
  cannot disagree about which rules apply.
* The block is a `CSSSupportsRule` (type 12, `CSSRule.SUPPORTS_RULE`)
  with `conditionText`, `cssRules`/`rules`, `insertRule`, `deleteRule` and
  `cssText`, registered beside `CSSMediaRule`. `cssText` serializes the
  block exactly as Chromium and jsdom serialize it, byte for byte.

## Verification

* The row's table re-measured on Chromium 158 and jsdom 31 (installed
  this session through `tools/selectors/diff_selectors.py`'s pinned
  runners): all sixteen answers of the four-block probe — the four
  colours, `cssRules.length`, every `type`, every `conditionText`, the
  serialized `cssText`, the child count — are identical in the engine,
  Chromium and jsdom, where before the phase the engine read all four
  blocks as applied and had no `conditionText` at all.
* `make suite SUITE=tests/suites/1007-getcomputedstyle-asks-the-supports-condition.cpp`:
  one suite passes, covering the row's table, a `@media`/`@supports`
  nesting (both conditions asked), a `@layer` guard (its rules still hold
  unconditionally), a script inserting a block at the sheet, inserting a
  rule into the block, the read-only `conditionText` (a write leaves the
  condition the sheet was parsed with, as both references answer), and
  deleting the block. Every scripted answer was measured on both
  references before it was pinned.
* `make test` 939/939; js-conformance 1154/1158 and everyday 90/90;
  verify-bytecode 950/950 agree with 31/31 still refused;
  dom-conformance 678/678; WPT 9570/9824 with 0 unlisted; URL 1188/1188;
  XML 1718/1718; HTML 1973/1973; reference-diff 0/293 boxes; reftests
  ledger exact (140 pairs); the six computed lanes 0 disagreements;
  `check_docs`, `check_numbers`, `check_suites` 0 failures.
* One expectation in `tests/test_suite.cpp` had recorded the old
  limitation — `insertRule('@supports …')` was asserted to throw
  `SyntaxError` ("an at-rule this engine does not hold"). Chromium and
  jsdom both take the rule, so it now asserts the rule lands as a
  `CSSSupportsRule` with its condition.

## The landing session's page, 10 December 2026

The person's landing session took the pull request back at `0ff16d6`
with a page of its own: forty-one conditions, each in its sheet of the
kind `#pN { … } @supports <cond> { #pN { … } }`, six questions per sheet
(the computed colour, the sheet's length, the supports rule's type,
condition, children and first selector) plus the insert/delete
mutations, run against Chromium 158 through `tools/watch/try.sh`. Eight
of its 258 answers the first cut had lost; all eight are mended, and
the trial now answers **182 of 258 with the browser, none lost** (the
eight still differing are `color: not-a-colour` and friends — row 922's
`supports_declaration` leniency, where main is wrong too, so they are
left, not lost).

What the page asked that the first cut got wrong, and what was done:

* **A condition the grammar refuses must make the whole at-rule
  invalid** — `(display: grid) and (color: red) or (width: 1px)` (`and`
  and `or` mixed without parentheses), `(display: grid` (unclosed), and
  `garbage` (a bare identifier) are all dropped: the block is not in the
  sheet, its children are not in the sheet, and `cssRules[1]` is nothing
  to read — a TypeError, as both references answer. The engine kept
  these before because the parser only consumes children when the
  condition parses; the CSSOM rule list now holds a block only when the
  condition is valid, and the cascade walks what the list holds, so the
  read and the paint still agree. (`CSS.supports` is unaffected: it has
  its own `valid` gate, from #893.)
* **`not(display: nonsense)` is a function, not the keyword** — the
  block is kept and answered false (general-enclosed), where
  `not ( … )` with the space is the keyword and refuses the chain that
  follows it.
* **A parenthesised chain is one condition** — `((display: grid) and
  (color: red))` is kept and answered true: the validity walk recurses
  through the parentheses into the chain inside.
* **Two declarations `supports_declaration` refused** — a custom
  property with an empty value (`(--x:)`) is a declaration, and
  `mask-repeat` is a property whose values are the six the references
  take; `(mask-repeat: nonsense)` stays false.

The page's `sheet N length` and `cssRules[k]` answers are the ones this
phase's own suite now pins, next to the row's `getComputedStyle` reads.

A second, generated page — 420 conditions built from fourteen atoms
alone, under `not`, `and` and `or` — then lost ten answers, and both
references agree on all ten. Two were grammars the engine answered too
generously and the leniency **inverted** under negation: `(color:
nonsense)` and `(width: nonsense)` are false, so `not (color: nonsense)`
is true and the direct form is what a plain page shows — Chromium 158
and jsdom 31 both answer `(color: nonsense)` false, and the engine
answered it true. `supports_declaration` now asks the engine's own
`CssColor::parse` for `color` and the resolver's length grammar for
`width` (the units `StyleResolver::parse_length` takes, a unitless
number only as zero, the width keywords, math functions by shape). The
other eight were `selector()`: the function takes a **single complex
selector**, so a top-level comma makes a list and refuses the condition
— `selector(div, span)` and `selector(a, b)` are false in both
references while `selector(:is(div, span))` (its comma is inside the
function) is true. The evaluation now walks the inner text for a
top-level comma before parsing; the block is still kept either way.
Both pages then answer **LOST 0** — the generated page 1,494 of 2,520
mended, the forty-one-condition page 186 of 258.

A third page, generated from the grammar itself — every production of
`<supports-condition>`, `<supports-in-parens>`, `<supports-feature>`
and `<general-enclosed>`, nested, spaced and unspaced, upper and lower
case, asked through a style sheet, `insertRule`, `CSS.supports` and
inside `@media` — lost 169 of 5,007 answers and then, with this round,
answers **LOST 0 with 2,660 mended**. What it asked for:

* **The operator needs whitespace after it, not before.** Chromium reads
  `(a)and (b)` as `(a) and (b)` and refuses `(a) and(b)` — from
  `insertRule` it throws `SyntaxError`, and in a sheet the at-rule is
  invalid — so the split matches `and`/`or` with whitespace after the
  word and no identifier character before it, in the grammar check and
  the answer alike.
* **Any balanced parentheses is a `<supports-in-parens>`.** `(foo)`,
  `()`, `(1px)`, `(display)` and `selector()` are kept in the sheet with
  their text and answered false; `not` of them is true and `or` with a
  true side is true. The validity walk no longer asks what the inner
  text means — that is the evaluator's question.
* **`not` is read once, at the front.** `not not ( … )` and
  `(a) and not (b)` are not conditions: `insertRule` throws `SyntaxError`
  on them as both references do, and a sheet drops them.
* **Two grammars `supports_declaration` now asks:** `!important` rides
  along in a condition's declaration (`(display: grid !important)`
  holds), and `-webkit-appearance` is a property the browser has.
* **The font functions are productions of the grammar**, answered
  against the technologies and formats the engine knows:
  `font-tech(color-COLRv1)` and `font-format(woff2)` hold,
  `font-format(nonsense)` does not.
* **A calculation that does not parse is not a length** —
  `(width: calc(1px + ))` is false, so its negation is true.
* **The tokenizer's own cases, run as cases.** A page generated from
  the tokenizer — every whitespace kind, a comment in every gap, each
  keyword letter escaped both ways, three bracket kinds with the wrong
  thing glued to each, four doors apiece — answers LOST 0 (1,569
  answers, 797 mended), its `conditionText` and insert pairs included.
  It pinned: an identifier's first character takes what an escape
  spelled (`an\d (foo)` is the function `an<CR>(foo)`), where a raw
  space still makes `and (foo)` not a function; a prelude stores its
  comment verbatim (`conditionText` reads `not/**/(foo)` as written,
  where a comment dropped without a separator read it as the false
  function `not(foo)`); a comment in a condition is a space and an
  escape writes its letters; `url(x/**/y)` is false by the bracket
  pairing, `url/**/(x)` true; and `selector(` must wrap the whole
  string. A comment before a rule is not part of its selector: the
  rule list reads the comment-free text and only `@supports` keeps the
  raw one, which is what `diff-rules` (67 failures after the raw
  reading) asks back to exact.

## Boundaries

* `@layer` blocks are still flattened into the sheet; Chromium answers
  type 0 for the layer rule where the engine answers the child style
  rule's type 1. The group-rule object model for `@layer` (and
  `@container`) is row 8's, untouched here.
* `CSSConditionRule` is not a shared interface: `conditionText` is on
  `CSSSupportsRule` only. `CSSMediaRule.conditionText` is unmeasured and
  unclaimed.
* The setter: `conditionText` is read-only in this engine, and a write
  leaves the parsed condition — which is what both references answered
  when it was probed, though the attribute is writable in the spec's
  `CSSConditionRule`.
* A condition whose answer the engine's own `supports_declaration` gets
  wrong (row 922's open `CSS.supports` leniency, e.g.
  `color: not-a-colour`) is still answered wrong here — by both cascades
  together, so the read and the paint agree either way. The suite pins
  only the cases the references agree the engine gets right.
* The sheet-level `insertRule` default index (append here, insert at 0 in
  both references) predates this phase and is not specific to
  `@supports`; it is untouched.
* Three declaration rows — `(size: a4)`, `(-webkit-box-flex: 1)`,
  `(width: attr(x))` — hold in Chromium (a registered page property,
  a registered `-webkit-` alias, `attr()` in a length). The person
  decided them to the browser's list (the font-tech precedent): the
  two properties joined `supports_declaration`'s known set — an
  unregistered name stays false in both — and `attr(` joined the
  length grammar's function shapes, and the landing page answers
  LOST 0.
* **The independent page's last 31.** A width takes no negative
  length, a margin's pieces are lengths, percentages, `auto` or
  substitutions, a z-index is an integer, `writing-mode` joined the
  property list, and the selector parser refuses a `:has()` inside a
  `:has()`'s argument (`:has(a)` and `:not(:has(a))` unchanged) —
  each measured on the 264-condition independent page, which now
  answers LOST 0 with `mended 967`, and the 625-condition page
  unchanged at `mended 2660`, LOST 0.
