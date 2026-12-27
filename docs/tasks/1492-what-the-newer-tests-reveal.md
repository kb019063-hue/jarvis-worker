# What the newer WPT files reveal, now that they are vendored

Task: the copy of 27 December (`4ad746aa5690`) added fifteen failing subtests that
the copy of 14 November did not ask about. They are listed with a reason in
`tests/wpt/expected-failures.txt`; this task is to take them off it.
Files: `src/css/CssParser.cpp` (the `flex` shorthand), the grid computed-value path,
`src/dom/Node.cpp` (`normalize()`), `tests/wpt/expected-failures.txt`, `Makefile`
(`WPT_FLOOR`)
No phase, no finding: filed by Phase 1492 as the work its re-vendor uncovered.

## Three pieces, in the order they are worth doing

1. **`flex-negative-number-accepted` (5 rows) and `flex-component-after-length-accepted`
   (3 rows)** — one file, `flex-invalid.html`, two defects in the `flex` shorthand's
   parsing: a negative `<number>` is accepted for `flex-grow`/`flex-shrink`, and a
   component after a `<length>` or `auto` is accepted *and reordered* (`1 3px 2` becomes
   `1 2 3px`). The second says the parser checks order and not grammar, which is worth
   looking at for its own sake: the same code path decides other shorthands.
2. **`normalize-descendants-after-siblings` (1 row)** — `Node::normalize()` merges the
   sibling run at its own level before recursing; the specification's algorithm is
   depth-first, and the newer test reads the difference through mutation records. Small,
   self-contained, and the other two subtests of that file already pass.
3. **`grid-resolved-tracks` (6 new rows, 177 already listed)** — the largest bucket in
   the suite and not a new defect: `getComputedStyle` answers a grid track list with the
   specified functions instead of the resolved sizes. Taking rows off this word is a
   real piece of layout work; whoever starts it should read the 177 rows first, because
   they are one mechanism and a fix will move many of them at once and raise the floor
   by an amount nobody has predicted.

## Also open, and found on the way

`ARCHITECTURE.md`'s Known gaps, item 9, quotes **10,136 / 10,390 across 208 files** —
the ledger's figure when #1458 amended it. `docs/metrics.json` now says **11,633 /
11,899 across 297 files**, because this pull request re-measured it. The clause is
therefore stale again, and it will go stale with every re-vendor until it is *marked*:
`tests/wpt/README.md` and `docs/rules/notice.md` allow an amendment to a frozen document
only through a pull request that names it alone, and `tools/ci/check_numbers.py` has a
marker form (`<!--metrics:wpt/frac-->`) that makes `make metrics` refresh a published
figure instead of leaving it to rot. A follow-up pull request should put item 9's
figures behind markers so the frozen list stops disagreeing with the ledger on a schedule
rather than by accident.

## Files

`tests/wpt/README.md`, `tests/wpt/MANIFEST.txt`, `tests/wpt/expected-failures.txt`,
`docs/phases/1492-the-pin-moved-to-the-present-upstream-commit.md`,
`docs/findings/1492-the-pin-moved-to-the-present-upstream-commit.md`.
