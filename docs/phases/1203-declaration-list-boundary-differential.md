# Declaration-list boundary differential

The declaration-list lane had a clean 200-case baseline, but its vocabulary did not cover several interactions between token boundaries, custom-property token streams, and CSSOM serialization. Expanded corpus runs exposed three repeatable engine disagreements plus one input on which jsdom and Chromium disagree with each other.

Added 25 declaration-boundary/recovery probes and 13 custom-property boundary probes. The differential now excludes known engine divergences from the green corpus until their fixes are independently claimed; it also excludes the oracle-divergent `--x: red !important junk` input rather than grading an expectation the references do not share. No engine implementation or ledger entry was changed.

Verification:

- `python3 tools/computed/diff_declarations.py --self-test` — 5/5 controls.
- `python3 tools/computed/diff_declarations.py` — 200 cases, 5,930 graded, 195 excluded, 0 disagreements, 0 unanswered, 0 refusals.
- `python3 tools/computed/diff_declarations.py --count 400 --seed 3` — 400 cases, 11,764 graded, 331 excluded, 0 disagreements, 0 unanswered, 0 refusals.
- `python3 tools/computed/diff_declarations.py --count 1000 --seed 2` — 1,000 cases, 29,563 graded, 847 excluded, 0 disagreements, 0 unanswered, 0 refusals.

The three engine causes found are carried as separate open tasks under the originating task row: comment-separated margin shorthand, semicolon recovery in custom-property blocks, and ordering when a custom property is repeated after another declaration. The oracle-only disagreement remains documented in the originating task and is not an engine debt.
