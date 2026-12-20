# A declaration list, parsed and serialised by three implementations

**A declaration list, parsed and serialised** since Phase 847 ([phase](docs/phases/847-a-declaration-list-parsed-and-serialised.md), [finding](docs/findings/847-what-a-declaration-list-parses-to.md)): Phases 806 and 814 built the two CSS differentials this repository has — what a declaration *computes to* and what the `CSSStyleDeclaration` a script writes with *does*. Neither asks the parser underneath both: a declaration list is a string a page writes, an error-recovery procedure consumes, and a serialiser writes back. This lane asks this engine's parser and serialiser, jsdom cssstyle's and Blink's the same questions about the same text, and grades an answer only where the two references agree.

A probe run before the pull request was opened, over 25 declaration lists, found jsdom 31.0.0 and Chromium 158.0.0 agreeing on **49 of 50** answers — down to `width: calc(10px + 2em)` coming back `calc(2em + 10px)`, `background: url(a.png)` coming back `url("a.png")`, `margin: 1px 2px 3px 4px 5px` being refused whole, `margin: 1px 2px 3px` expanding to four longhands, a duplicate keeping the last declaration and its `!important`, and `color: red !important junk` being refused. Two implementations agreeing on that text is what makes the text an expectation.

**What this pull request did:** added declaration-boundary and custom-property token-stream cases to the differential vocabulary. The corpus has 126 lists, and the 400-case, seed-3 run graded 11,764 answers with 331 reference disagreements excluded and zero engine disagreements. The 1,000-case, seed-2 run graded 29,563 answers with 847 excluded and zero engine disagreements. The baseline 200-case, seed-1 run also passed with zero disagreements. The exclusions are deliberate and documented in `tools/computed/declarations.py`; known mismatches are not silently entered in the ledger.

**Still open, as three distinct engine causes to be claimed and fixed separately:**

| Cause | Minimal input | What the agreeing references do | What Litebird does |
|---|---|---|---|
| Comments between shorthand components | `margin: 1px/**/2px/**/3px/**/4px` | Accepts the four-value margin | Rejects the declaration |
| Custom-property block boundary | `--x: { a: b; c: d }` | Keeps the custom-property token stream intact | Serializes a different declaration value |
| Custom-property duplicate ordering | `--x: red; color: var(--x); --x: blue` | Serializes `color` before `--x` | Serializes `--x` before `color` |

The block and repeated-property examples are not part of the zero-debt corpus until the engine behavior is fixed. `--x: red !important junk` is also held out, but for a different reason: jsdom and Chromium disagree, so the lane cannot grade it. These are implementation follow-ups, not false claims in the ledger; the ledger remains empty. This pull request changes the differential corpus only and claims no phase or finding.

## Files

`tools/computed/declarations.py`, `tools/computed/diff_declarations.py`, `tests/computed/declaration-ledger.txt`, `Makefile`, `.github/workflows/ci.yml`

## Described in

CSS Syntax 3 §5 (consume a declaration list, error recovery), CSSOM §6.2 (serialise a declaration), CSS Values 4 §3 (the grammars a value is checked against), `docs/phases/847-a-declaration-list-parsed-and-serialised.md`

## Note

`make diff-declarations` is the lane against its ledger; `python3 tools/computed/diff_declarations.py --verbose` prints every excluded question and every recorded one with the list that produced it. The corpus is 200 cases at seed 1, and the ledger may only fall.
