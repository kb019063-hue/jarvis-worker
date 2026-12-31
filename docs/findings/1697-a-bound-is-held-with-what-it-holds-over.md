# Finding 1697: a bound is held with what it holds over

`tools/conformance/run_wpt.py` has had the right shape for a year, and
`tools/ci/check_docs.py` did not. Both hold a number that says *"this much may be
missing and the run still stands"*, and both compute the missing thing to compare
against it. The difference is one return value.

`absent_verdict()` in the WPT runner, when the count is **inside** the bound:

```python
if len(stale) <= bound:
    return True, [f"{len(stale)} listed lines are not named at this clock, the bound being {bound}:", where]
```

It stands, and it names them — per file, with counts, sorted worst first. Its
docstring says why the number exists at all: *"A positive bound is the sanitizer
lane's: the clock does lose lines — `dom/events` loses 59 of them at 600 s, run
52094253278 — and a listing that rots loses more than that, so **the lane holds a
number rather than nothing**."* A bound you cannot see through is nothing.

`lost()` in `check_docs.py` had the same computation and the opposite treatment:

```python
if len(gone_lines) > MAY_LOSE_LINES:      # 40
    problems.append(...)
return problems
```

and `check_kept()` printed `it has the rows and the lines of {which}` whenever
`problems` was empty — so between one and forty missing lines it printed a sentence
asserting the lines were there. `MAY_LOSE_LINES = 40` is #452's, and its comment is a
story about a copy of `AGENTS.md` that lost 206 lines and merged with every check
saying ok; the number was raised to stop that *class* of accident, and what it took
with it was the evidence of the small one.

## What it cost before it was said

**29 December 2026.** While inserting a rule into `AGENTS.md`, the edit anchored on a
line that is the first half of a sentence and dropped the second:

```
   moment, as it is. **Read #N's comments again before every push**: the take
-  can arrive while you work, and a moved head leaves its lot (#1555, 29 December).
```

One rule sentence about a moved head leaving its lot, cut where the agent could not
see it, in the file every agent reads before every task. `check_docs.py --base
origin/main` said `0 failure(s)` and printed the ok above. Found only by reading the
diff afterwards; written up in [finding 1685](1671-a-clause-cut-short-and-a-word-joined-to-its-neighbour.md)
and corrected there the next morning, because that finding asked for a check that
already existed and mis-stated which half was missing. This is the half.

## What is wanted now, and what is not

Phase 1697 brings `check_docs.py` to the runner's shape: the count is computed by
`gone_lines()`, and a non-empty count under the bound prints a `WARN` naming it and
the first line. Nothing changed in what fails.

Not wanted: shrinking `MAY_LOSE_LINES`. Forty is a considered number with a date, a
pull request and a reason in the comment above it, and every agent edits this file
with `sed` under it — a bound tuned to a WARN is a bound nobody will keep. And not
wanted: making the WARN a FAIL. A legitimate rewrap of a rules paragraph produces the
same count, and a checker that cries at rewraps gets ignored the way #452's did.

**Still open, and it is the record rather than the code.** #1685's finding says the
missing-line check has "no counterpart for the rules' prose"; it has one, and this is
what was missing from it. #1685's head was taken into a lot at 03:39 on 30 December, so
that text cannot be amended by push — only by the comment posted there, which points
here. When it lands, the sentence should be made to say what this one does, or the next
agent will set out to write a check that has been there since #452.

Checked and *not* open: `check_size` prints its budgets with their numbers
(`AGENTS.md: 78,932 / 84,000 bytes without them (79,165 in all)`), so it has no silence
of this kind. The squeeze of 29 December was visible on its face; `main` raised both
budgets the next day, to 42,000 and 84,000.
