# A group rule is serialised on one line

**A group rule is serialised on one line** since Phase 853 ([phase](docs/phases/853-a-stylesheet-s-rule-list-inserted-and-deleted.md),
[finding](docs/findings/853-what-a-stylesheet-s-rule-list-is.md)): Phase 853 built the rule-list
differential — a `<style>` sheet's `cssRules`, each rule's `cssText`, `selectorText`, `style`, `type`,
index and parent, one write through `insertRule`/`deleteRule` and what it returned, and nine rules a
sheet cannot take and the error each threw — asked of this engine, jsdom 31.0.0 and Chromium 158.0.0
and graded only where the two references agree. They agreed on all 6,370 answers and this is one of
the six causes behind the 1,119 that disagree. Nothing is fixed yet.

`@media print { p { color: red } }` reads back as `@media print {\n  p { color: red; }\n}` in both
references — the block's rules indented two spaces, one per line, the closing brace on its own — and as
`@media print { p { color: red; } }` here. An empty one is `@media print {\n}` there and `@media print
{  }` here. CSSOM §6.4.3 defines a group rule's serialisation, and the line breaks are part of it
because a sheet's `cssText` is text a page can write back: 66 answers, spread over the sheets that hold
an `@media` rule and over the rule an `insertRule` of one creates.

**Phase 882** ([phase](docs/phases/882-group-rule-serialization.md),
[finding](docs/findings/882-group-rule-serialization.md)) fixes `@media` and
`@container` text, including empty and nested groups. The 200-sheet differential
fell from 908 to 850 disagreements, 58 fewer on the current baseline; after Phase 875 landed it fell from 870 to 812. The earlier
claim that both references serialize keyframes alike was incorrect: jsdom 31 and
Chromium 158 disagree even for an empty keyframes rule.

**Phase 1109** ([phase](../phases/1109-a-group-rule-is-a-rule-of-its-own.md),
[finding](../findings/1109-a-rule-that-was-not-there.md)) does the rest of it:
`@supports`, `@layer name { }`, `@layer a, b;` and `@container` are rules of the
sheet holding rules of their own (`CSSSupportsRule`, `CSSLayerBlockRule`,
`CSSLayerStatementRule`, `CSSContainerRule`), `CSSStyleRule` has the empty
`cssRules` CSSOM gives it, `CSSMediaRule` has `conditionText`, and `@keyframes`
serialises one frame per line with `from`/`to` as `0%`/`100%` and a quoted name
as an escaped identifier. Three pages, 383 lines, 0 differing from Chromium 158
where `main` differs on 266; 1,001 suites pass and the rule-list lane is 0.

`keyframes_are_rules_of_the_cssom` in `tests/test_suite.cpp` had asserted the
old `from|to` under the comment "kept as written"; that was this engine's
behaviour and not the reference's, and it is updated.

**Phase 1176** ([phase](../phases/1176-css-grouping-rule-owns-the-shared-members.md),
[finding](../findings/1176-css-grouping-rule-members-were-copied-onto-subclasses.md))
moves `cssRules`, `insertRule` and `deleteRule` to
`CSSGroupingRule.prototype`, with media, supports and container rules inheriting
through `CSSConditionRule`. Chromium 158 keeps `CSSStyleRule` directly under
`CSSRule` and gives it its own child-list methods, so it stays separate. The
non-standard `rules` alias is not installed on `CSSGroupingRule`.

**Still open:** (three of the four bullets below were closed on main before
Phase 1817 re-measured them; kept here as the record, with the one remainder)

- ~~the layer cascade order (`@layer a` before `@layer b` does not decide
  which declaration wins)~~ — decided in the computed cascade, pinned by
  suite 1218; re-verified in Phase 1817 (statement order, block order,
  unlayered above layered, the important reversal).
- ~~`@supports`' condition, which is never asked so a block always
  applies~~ — asked since Phase 1007; re-verified in Phase 1817.
- ~~`CSSLayerStatementRule.nameList` as a plain `Array` rather than a frozen
  `ObservableArray`~~ — **Done in Phase 1817**: one frozen array per rule,
  the same object on every read
  ([phase](../phases/1817-a-layer-statements-name-list-is-the-one-frozen-array.md),
  [finding](../findings/1817-a-layer-statements-name-list-was-a-fresh-array-every-read.md)).
  ObservableArray itself (observation) is not built; only this list takes
  its shape.
- **Still open:** a `@keyframes` name that is an escaped identifier rather
  than a string: `@keyframes \31 23 { … }` reads its `name` back as
  `\31 23` where the decoded identifier is `123` (measured in Phase 1817;
  the `cssText` escaping of a digit-led name is a separate question from
  the decoded `name`).

Other CSSOM serialization and query normalization are outside this slice.

## Files

`src/js/DomStyleBindings.cpp` (the rule serialiser)

## Described in

CSSOM §6.4.3 (serialise a group rule), §6.4.6 (serialise a rule),
`docs/findings/853-what-a-stylesheet-s-rule-list-is.md` (cause 5)

## Note

An answer is one line in this lane's protocol, so both sides write the newlines as `\n`; that is
what made this cause legible instead of a truncated answer.
