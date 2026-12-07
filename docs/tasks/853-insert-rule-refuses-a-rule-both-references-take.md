# `insertRule` refuses a rule both references take

**`insertRule` refuses a rule both references take** since Phase 853 ([phase](docs/phases/853-a-stylesheet-s-rule-list-inserted-and-deleted.md),
[finding](docs/findings/853-what-a-stylesheet-s-rule-list-is.md)): Phase 853 built the rule-list
differential — a `<style>` sheet's `cssRules`, each rule's `cssText`, `selectorText`, `style`, `type`,
index and parent, one write through `insertRule`/`deleteRule` and what it returned, and nine rules a
sheet cannot take and the error each threw — asked of this engine, jsdom 31.0.0 and Chromium 158.0.0
and graded only where the two references agree. They agreed on all 6,370 answers and this is one of
the six causes behind the 1,119 that disagree. Nothing is fixed yet.

Two texts a sheet takes are refused here. `sheet.insertRule('p { color: red')` — a block left
open at the end of the string — is a rule to both references, because CSS Syntax 3 §5.4 ends a block
at EOF. `sheet.insertRule('@media { p { color: red } }')` — an empty media query list, which CSS
Media Queries 4 §3 reads as *all* — is a rule to both. This engine throws `SyntaxError` at each, so a
script that inserts and catches to fall back behaves differently here, and a script that reads
`cssRules.length` sees a list two shorter after nine inserts. 400 answers, plus the 200 of the list
length that follows.

**Still open:** The rule-parsing entry point `insertRule` uses, told apart from the sheet parser it shares with
`<style>`: at EOF an open block is closed rather than refused, and an empty media query list parses.
Both are the engine being *stricter* than the two references, which no earlier lane had a row for —
their defects were all the engine accepting what should be refused — so the fix wants the two shapes
measured before and after, not just the exception name.

## Files

`src/js/DomStyleBindings.cpp` (`insertRule`, the one-rule parser), `src/css/CssParser.cpp`

## Described in

CSS Syntax 3 §5.4 (consume a block), CSS Media Queries 4 §3 (an empty query list),
CSSOM §6.4.2 (`insertRule`), `docs/findings/853-what-a-stylesheet-s-rule-list-is.md` (cause 2)

## Note

The `<style>` element's own parser is the one #847's rows are about; this is the other entry
point, and whether the two agree today is a question the corpus could ask by inserting the same text it
writes into a `<style>`.
