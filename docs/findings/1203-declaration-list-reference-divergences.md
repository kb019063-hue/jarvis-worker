# Declaration-list references isolate three engine divergences

The expanded declaration-list differential found three independently reproducible cases where jsdom and Chromium agree but Litebird differs: comments between margin shorthand components cause Litebird to reject the declaration; a custom-property block containing a semicolon serializes differently; and a repeated custom property after another declaration is emitted in a different CSSOM order. These are defects in the engine and remain open, each recorded as its own row in the originating task's write-up. They were removed from the zero-debt corpus rather than written to an empty-ledger baseline or concealed as reference disagreement.

A fourth input, `--x: red !important junk`, is not graded because jsdom and Chromium disagree about it. It is not an engine finding.

The declaration corpus expansion itself is verified by `python3 tools/computed/diff_declarations.py --count 400 --seed 3` (400 cases, 11,764 graded answers, 331 excluded, zero disagreements) and `python3 tools/computed/diff_declarations.py --count 1000 --seed 2` (1,000 cases, 29,563 graded answers, 847 excluded, zero disagreements). The engine mismatches remain open for their respective follow-up tasks.
