# A stylesheet's rule list, inserted, deleted and read by three implementations

**A stylesheet's rule list** since Phase 853 ([phase](docs/phases/853-a-stylesheet-s-rule-list-inserted-and-deleted.md), [finding](docs/findings/853-what-a-stylesheet-s-rule-list-is.md)): the three CSSOM differentials this repository already has ask one element's declaration block — what it computes to (806), what the `CSSStyleDeclaration` a script writes does (814), and what a `style` attribute's text parses to (847). None asks the sheet: `document.styleSheets`, a sheet's live `cssRules`, each rule object's `cssText`, `selectorText`, `style`, `type`, index and parent, what `insertRule` returns and where it lands, what `deleteRule` leaves, and which rules a sheet refuses and with what error. This lane asks this engine, jsdom 31.0.0 and Chromium 158.0.0 the same questions about the same sheet, and grades an answer only where the two references agree.

A probe run before the pull request, over 18 questions about a `<style>` holding two rules, one `insertRule` at index 1 and one `deleteRule(0)`, found jsdom 31.0.0 and Chromium 158.0.0 agreeing on **all 18** — down to `margin: 0` serialised `0px`, `cssRules[0] === cssRules.item(0)`, `parentStyleSheet` identity, and the index an insert returns. The first run confirmed it at scale: **6,370 answers graded, 0 excluded, 1,119 disagree** — the largest disagreement of the four lanes, from a missing `sheet.media`, two rules `insertRule` refuses that both references take, an `@import` refused with the wrong error, and three serialisation differences.

**Still open:** whatever the first run found, each cause as a row of its own — six rows.

## Files

`tools/computed/rules.py`, `tools/computed/diff_rules.py`, `tests/computed/rules-ledger.txt`, `Makefile`, `.github/workflows/ci.yml`

## Described in

CSSOM §6.4 (a stylesheet's rules), §6.4.2 (`insertRule` and `deleteRule`), §4.2 (`MediaList`), CSS Syntax 3 §5.4 (consume a block), CSS Media Queries 4 §3 (an empty query list), `docs/phases/853-a-stylesheet-s-rule-list-inserted-and-deleted.md`

## Note

`make diff-rules` is the lane against its ledger; `python3 tools/computed/diff_rules.py --verbose` prints every recorded answer with the sheet and the write that produced it. The corpus is 200 cases at seed 1, and the ledger may only fall.
