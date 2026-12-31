# Phase 1697: a check that tolerates now says what it tolerates

`tools/ci/check_docs.py`, one file, no engine, no test.

## What it did before

`lost()` already computed the lines of the base's `AGENTS.md` and `docs/rules/` that
stand nowhere in the branch's copy, and failed at **`MAY_LOSE_LINES = 40`**. Below
that number it returned no problem, and `check_kept()` printed, unconditionally:

```
  ok    AGENTS.md: it has the rows and the lines of origin/main
```

The count existed; the print threw it away. On 29 December, while adding a rule to
`AGENTS.md`, a `sed`-anchored edit cut #1555's sentence — *"**Read #N's comments
again before every push**: the take"* / *"can arrive while you work, and a moved head
leaves its lot"* — in two and deleted its tail. That line printed as shown above, the
run exited 0, and the pull request went out. It was caught by reading the file, not
by the checker, and it is written up in finding 1685 of #1685 (not on `main` yet, so not linked: its head is in a
lot since 03:39 on 30 December), with the correction posted as a comment there: that
finding asked for a missing-line check that already exists, and what was missing is the
silence, not the check.

## What it does now

The counting moved out of `lost()` into **`gone_lines(base_text, here_text,
base_rules, here_rules)`**, so the same list is available to both callers, and
`check_kept()` prints it when it is non-empty and inside the tolerance:

```
  ok    AGENTS.md: it has the rows and the lines of origin/main
  WARN  AGENTS.md: 1 line(s) of them are not here, inside the 40 this file may lose —
        the first: "can arrive while you work, and a moved head leaves its lot (#1555,
        29 December)". `git diff 74a938c -- AGENTS.md` says whether this pull request
        took it; if it did, that is a line of the rules gone, whatever the tolerance allows.
```

**Nothing fails that passed, and nothing that failed now passes.** `MAY_LOSE_LINES` is
untouched, because the number is #452's: a copy of `AGENTS.md` from before its morning
landed on `main` with 206 lines missing and every check saying ok, and the comment above
the two bounds still carries that story and the instruction that a pull request which
means lines to go says so in its own number. The tolerance was never the problem; the
word `ok` was.

Three cases joined `own_cases()`, so the behaviour is pinned beside the ones it reads:

| case | expects |
| :--- | :--- |
| one rule line rewritten away | `gone_lines` = 1, `lost` = `[]` — tolerated, and said |
| forty-one gone | `gone_lines` = 41, `lost` non-empty — the FAIL path intact |
| the missing line stands in a file of `docs/rules/` | `gone_lines` = 0 — the moved-passage exemption still holds |

`check_docs.py's own cases (37)` pass. Measured on this branch: the one-line deletion
above (reproduced, then reverted) and the forty-one-line deletion, each against
`origin/main`, both printed and both with the exit status they had before.

## The line it is not

This does not make an agent's edit correct — it makes it visible, which is the most a
checker here claims. `AGENTS.md`'s rules are wrapped prose, so a *legitimate* rewrap
also lands in this count: it is a WARN naming lines, not an assertion that a sentence
was lost, and the `git diff` it prints is how you tell the two apart.
