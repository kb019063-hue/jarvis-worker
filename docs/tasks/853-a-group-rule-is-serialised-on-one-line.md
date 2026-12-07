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

**Still open:** `@keyframes` formatting and the group-rule object models for
`@supports` and `@layer`, which currently flatten their children. Container rules
still lack their own CSSContainerRule interface and live child list; this change
only fixes their exposed text and the sheet writer. Other CSSOM serialization and
query normalization are outside this slice.

## Files

`src/js/DomStyleBindings.cpp` (the rule serialiser)

## Described in

CSSOM §6.4.3 (serialise a group rule), §6.4.6 (serialise a rule),
`docs/findings/853-what-a-stylesheet-s-rule-list-is.md` (cause 5)

## Note

An answer is one line in this lane's protocol, so both sides write the newlines as `\n`; that is
what made this cause legible instead of a truncated answer.
