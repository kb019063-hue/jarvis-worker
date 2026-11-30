# Where a write-up goes

`ARCHITECTURE.md` describes the engine **as it is**. `AUDIT.md` holds the
findings that are **still open**. Neither is a log of work.

They became one. Over the first 60 phases `ARCHITECTURE.md` grew to 435 KB, of
which **86% (374 KB, 46 sections) is phase write-ups**, and `AUDIT.md` to
296 KB, of which **56 of 69 findings are resolved**. An agent claiming a task
has to find two integers in all that — the next free phase number and the next
free finding number — which meant reading 731 KB of markdown to extract two
numbers, and still colliding, because two agents that looked at the same moment
took the same one.

So a write-up goes here instead, and the number is the number of the pull
request that brings it: #360 writes `phases/360-….md` and
`findings/360-….md` (AGENTS.md, "Before starting", point 2; until 24 November
2026 the number came from `python3 tools/next_ids.py`, the next free one, and
agents who asked in the same minute still collided).

## A phase write-up

**`docs/phases/NN-short-title.md`** — `NN` the phase number, then a hyphen,
then a few lower-case words separated by hyphens. One file per phase.

```
docs/phases/56-cross-origin-window-reflection.md
docs/phases/60-unicode-normalize-and-collation.md
```

## A finding

**`docs/findings/NN-short-title.md`** — the same naming. `AUDIT.md` keeps the
open findings and a one-line pointer to each file here.

## A task

**`docs/tasks/NAME.md`** — one file per task of the table "Open tasks" of
`AGENTS.md`, since 30 November 2026. The row of the table is the task's title
and a link to its file; the file is the task:

```
# The title, as the row has it

**The title** since Phase N ([phase](docs/phases/N-....md), ...): what the
phases behind it did, a paragraph for each.

**Still open:** what is left, in so many words.

## Files

`src/...`, `tests/...`

## Described in

`docs/phases/N-....md`, the sections of the specifications

## Note

how to start, what to measure against
```

A pull request works in the file of its own task and changes no other
(`python3 tools/ci/check_pr.py claim N` says so when it does). A task that a
pull request finds and leaves open is a new file, **`docs/tasks/N-a-few-words.md`**
with N the pull request's number, and a new row under the row it came from.
The files without a number are the rows that stood in the table that day:
`python3 tools/ci/check_rows.py --split` made each from its row, changing
nothing but a space for a paragraph break where a sentence ended and the next
began in bold, and `--unsplit NAME` prints the row again. `python3
tools/tasks.py` lists the tasks, and `python3 tools/tasks.py N` prints one.
(AGENTS.md, "The files every pull request changes", point 4.)

## What goes in one

The same four things `AGENTS.md` asks for, in the same order:

1. what was wrong,
2. what changed,
3. how it was verified — **a command anyone can run, and the number it prints**,
4. what is still open.

## Why files and not sections

Two agents writing at once each add a file and never touch the other's. A
section has to be appended to a file both of them are editing, which is why
`AGENTS.md` says *"do not re-wrap or reorder what is there"* — and that rule is
why the phase sections already in `ARCHITECTURE.md` are out of order (36 sits
before 34, and 49 and 50 before 46 and 48). New files do not have that
problem, and they can be moved, sorted and renamed without a merge conflict.

## What happened to the sections that were there

They moved here, on 2026-11-17: 46 phase write-ups out of `ARCHITECTURE.md`
(435 KB → 71 KB) and 56 resolved findings out of `AUDIT.md` (296 KB → 38 KB).
Nothing was deleted and nothing was rewritten — each file is its section, in
the same order, and every heading the two documents had is still somewhere in
the repository. What is left in them stays exactly where it is: do not edit,
reorder or delete it in passing.

Each document ends with an index of what moved out of it. The number in a
filename here is what counts: the index is for a reader, and
`tools/next_ids.py` reads the filenames.

## The rules at length

**`docs/rules/NAME.md`** — one file for each section of the rules of
`AGENTS.md`, since 30 November 2026: the section as it stood that day, with
what happened to bring each rule about. `AGENTS.md` has the rule, in a
sentence or two; `docs/rules/README.md` lists the files and says how an
entry is added. They are not read before a task.

## The other files here

`state.json` holds the durable floors for the two counters. It says what it is
inside.

`metrics.json` holds the figures the documents publish that had to be
*measured* — a score from running a corpus — each with the command that
produced it and the day it did. The live numbers in `README.md` and
`ROADMAP.md` are written by `make metrics` from it and from the tree, so this
is where a score is argued with. It says what it is inside too.
