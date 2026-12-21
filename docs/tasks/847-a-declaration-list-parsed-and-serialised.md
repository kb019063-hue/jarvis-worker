# A declaration list, parsed and serialised by three implementations

**A declaration list, parsed and serialised** since Phase 847 ([phase](docs/phases/847-a-declaration-list-parsed-and-serialised.md), [finding](docs/findings/847-what-a-declaration-list-parses-to.md)): Phases 806 and 814 built the two CSS differentials this repository has — what a declaration *computes to* and what the `CSSStyleDeclaration` a script writes with *does*. Neither asks the parser underneath both: a declaration list is a string a page writes, an error-recovery procedure consumes, and a serialiser writes back. This lane asks this engine's parser and serialiser, jsdom cssstyle's and Blink's the same questions about the same text, and grades an answer only where the two references agree.

A probe run before the pull request was opened, over 25 declaration lists, found jsdom 31.0.0 and Chromium 158.0.0 agreeing on **49 of 50** answers — down to `width: calc(10px + 2em)` coming back `calc(2em + 10px)`, `background: url(a.png)` coming back `url("a.png")`, `margin: 1px 2px 3px 4px 5px` being refused whole, `margin: 1px 2px 3px` expanding to four longhands, a duplicate keeping the last declaration and its `!important`, and `color: red !important junk` being refused. Two implementations agreeing on that text is what makes the text an expectation.

**What Phase 1203 did** ([phase](docs/phases/1203-declaration-list-boundary-differential.md), [finding](docs/findings/1203-declaration-list-reference-divergences.md)): expanded the corpus with declaration-boundary and custom-property token-stream cases; diagnosed three reference-agreed engine divergences and one oracle disagreement; kept the ledger empty and recorded the three engine causes as separate follow-up tasks. The vocabulary has 126 lists. The 400-case seed-3 run graded 11,764 answers with 331 exclusions and zero engine disagreements; the 1,000-case seed-2 run graded 29,563 answers with 847 exclusions and zero engine disagreements. The 200-case seed-1 baseline also passed with zero disagreements.

**Still open:** the three engine defects documented in [comment-separated margin shorthand](docs/tasks/1203-comment-separated-margin-shorthand.md), [custom-property block boundary](docs/tasks/1203-custom-property-block-boundary.md), and [custom-property duplicate ordering](docs/tasks/1203-custom-property-duplicate-order.md). The oracle-only disagreement on `--x: red !important junk` remains ungraded because jsdom and Chromium differ. These cases are held out of the zero-debt corpus until the engine fixes are independently claimed and verified; the empty ledger is not being used to conceal the known divergences.

## Files

`tools/computed/declarations.py`, `tools/computed/diff_declarations.py`, `tests/computed/declaration-ledger.txt`, `AGENTS.md`, `docs/phases/1203-declaration-list-boundary-differential.md`, `docs/findings/1203-declaration-list-reference-divergences.md`, `docs/tasks/1203-comment-separated-margin-shorthand.md`, `docs/tasks/1203-custom-property-block-boundary.md`, `docs/tasks/1203-custom-property-duplicate-order.md`

## Described in

CSS Syntax 3 §5 (consume a declaration list, error recovery), CSSOM §6.2 (serialise a declaration), CSS Values 4 §3 (the grammars a value is checked against), `docs/phases/847-a-declaration-list-parsed-and-serialised.md`

## Note

`make diff-declarations` is the lane against its ledger; `python3 tools/computed/diff_declarations.py --verbose` prints every excluded question and every recorded one with the list that produced it. The default corpus is 200 cases at seed 1; expanded runs should also be kept green. The ledger may only fall.
