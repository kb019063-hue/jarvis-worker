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
