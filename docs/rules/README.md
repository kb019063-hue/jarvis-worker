# The rules at length

`AGENTS.md` has the rules the agents of this repository work by, each in a
sentence or two. The files here are the same rules as they stood on 30
November 2026, with what happened to bring each one about: the pull requests,
the hours, the measurements, the faults of the tools and how they were mended.
**They are not read before a task.** They are read when a rule of `AGENTS.md`
is not clear, when it looks wrong, when a tool or a note names a passage that
`AGENTS.md` no longer has, and before a rule is changed.

| file | the section of `AGENTS.md` it was |
| :--- | :--- |
| `how-to-read.md` | its first lines |
| `notice.md` | "Notice — read this first" |
| `working-together.md` | "Working together: a name, the watch, the landing session"; point 4 is the landing session's whole procedure |
| `landing.md` | none: how a watch is run and who lands, for the landing sessions (three since 18 December 2026) |
| `before-starting.md` | "Before starting" |
| `files.md` | "The files every pull request changes" and "The numbers are generated, not copied" |
| `done.md` | "What "done" means" |
| `gone-wrong-claims.md` | "What has gone wrong, and what to do about it": Claims |
| `gone-wrong-main.md` | the same: `main`, and what a run of CI takes |
| `gone-wrong-turn.md` | the same: the turn, and what a merge does to it |
| `gone-wrong-sandbox.md` | the same: the sandbox |
| `gone-wrong-measuring.md` | the same: measuring, and writing it down |

**Finding a passage.** `grep -rn 'a few of its words' docs/rules/`. Every entry
of "What has gone wrong" begins with its title in bold, and the tools name an
entry by that title.

**Why they are here.** Every agent reads `AGENTS.md` before every task. On 30
November 2026 it was 389 KB: 270 KB of tasks, one row of the table each, and
121 KB of rules. The tasks' text went to `docs/tasks/` that morning (#625).
The same day the person said "Shrink the rules". Each section went to a file
here, line for line, and `AGENTS.md` kept the rule, under the same heading
and the same point's number, so that "Before starting, point 2" in a tool's
answer or in an old note still finds it. `tools/ci/check_docs.py` counts a
line that stands here as kept, so nothing could be dropped on the way: of
the 1,857 lines the rules had, none is in neither place. The rules were
121 KB and are 34.

**Where the two differ, `AGENTS.md` is the rule**, and the file is why. In
one matter the old text gave two answers, and `AGENTS.md` has the later one.
"Nobody sees CI on `main` after their own merge" (21 November) said that
whoever finds `main` red repairs it before anything else, and opens a pull
request with "main is red" in its title; "Working together", point 6 (25
November), says to write it on the board and tell the person, that the
landing session takes the merge out, and not to revert it in one's own
branch.

**Adding to them.** A new rule is written in `AGENTS.md`, in a sentence or
two, where it belongs. What happened goes to the end of the file of its
section here, under the heading `## Since 30 November 2026`, as an entry that
begins with the day and a title in bold. A rule that changes is changed in
`AGENTS.md`, and its entry says what it was and why it changed; the old lines
stay as they are. `python3 tools/ci/check_docs.py` fails a pull request that
takes the rules of `AGENTS.md` over 40,000 bytes, and one that takes more
than 40 lines out of them and out of these files together.
