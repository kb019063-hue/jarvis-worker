# Finding 803 — eight rows still read as open after the phases that finished them

**Severity:** documentation. The engine was right, and every cited suite passes
on `0c2e98b`. The table still listed the eight items as open, so a survey of
the table picked them up as work to do, as the survey of Phase 785 did.

**Found by:** the second pass of the stale-row survey (after Phases 785 and 794).
Each row's title names a phase whose suite passes, and its task file names no
open item.

## Where it came from

This clone cannot show it. All eight phase documents, and the rows that say
"since Phase N", are first present in the same commit, `0c2e98b`, so the history
here does not say which change left a row unstruck. No origin is claimed.

The pattern is the one Phases 785 and 794 found: a row is struck only when someone
goes back to the table, and a phase that finishes a row does not always do that.

## Why it survived

- **The suite is green and the row title is history.** "Since Phase 638" reads as
  done, and a row looks open only when its task file is read.
- **Nothing compares the table with the suites.** A stale row costs nothing until
  someone picks it.

## What this finding does not cover

The Date rows (rows 23 to 38) look similar, but their task files say that
parsing and method gaps remain open, and the table has no open row for those gaps.
That is a different defect: open work the table does not show. It is not corrected
here. See Phase 803.

## Lesson

A row that a phase finishes should be struck in that phase's own change. If the
remainder is open, it should be a row of its own, so the table shows it.
