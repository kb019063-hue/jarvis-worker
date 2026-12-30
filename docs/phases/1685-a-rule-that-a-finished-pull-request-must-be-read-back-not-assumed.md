# Phase 1685: the rule that a finished pull request must be re-read, not assumed

Two files, both the protocol's own text, and no code: a rule added to
`AGENTS.md` (point 3 of "Working together", where taking `WIP:` off is described)
and its long copy in `docs/rules/working-together.md`.

## Why the rule exists

`gh pr edit` does not work in a sandbox, and the way it fails is designed to be
missed. On #1685, measured rather than remembered:

```
$ gh pr edit 1685 --repo … --title "WIP: probe title marker"; echo $?
GraphQL: Projects (classic) is being deprecated in favor of the new Projects
experience, see: https://github.blog/changelog/2024-05-23-sunset-notice-projects-
classic/. (repository.pullRequest.projectCards)
1
$ gh pr edit 1685 --repo … --body-file /tmp/probe.md; echo $?
GraphQL: Projects (classic) is being deprecated … (repository.pullRequest.projectCards)
1
$ gh pr view 1685 --json title,body   # unchanged, byte for byte
```

Both flags exit **1** and neither changes anything, so the failure is loud — except
that the message names Projects, a feature nobody mentioned, which reads as a
deprecation notice about GitHub's UI. Two shapes then hide the status:
`gh pr edit … | tail -2` answers with the *pipeline's* exit code (0), and
`>/dev/null 2>&1` throws it away. #1616 met both: it went into a landing lot
finished, green, un-drafted and **still titled `WIP:`**, and since the gate reads
the title, no watch could take it. Twenty-six minutes, found only because
`check_pr.py merge` said NO.

The rule says: patch with `gh api -X PATCH "repos/{owner}/{repo}/pulls/N"
-f title='…'` (or `-F body=@F`), which returns the new state, and read it back with
`gh pr view N --json title,isDraft,body` before calling anything finished.

## Two mistakes in this phase's own making, both kept in the record

**An unverified claim in my first draft.** I wrote, in the copy I queued on #1616's
thread, that `--title` exits 1 "while `--body-file` exits 0". The probe above says
both exit 1. The claim came from a command whose output I had piped, so I had read
the wrong status — the exact mechanism the rule is about. Fixed before the push.

**This phase broke the thing it was repairing.** My insertion was anchored to
`moment, as it is.` on main, where that line now ends a sentence that continues
(`**Read #N's comments again before every push**: the take` /
`can arrive while you work, and a moved head leaves its lot (#1555, 29 December).`).
Inserting after the first physical line split that rule in two, and rewriting the
block then deleted its tail — a sentence cut short by an in-place edit, which is
precisely what [finding 1671](../findings/1671-a-clause-cut-short-and-a-word-joined-to-its-neighbour.md)
was about. Restored, and the file now diffs against `origin/main` as an insertion
only.

## What is not claimed

No `docs/tasks/` row and no `AGENTS.md` table row: this is a rule, not an open task.
What the phase found about the checker is in the finding, with its reproduction, and
is offered as a follow-up rather than folded in here — `tools/ci/check_docs.py` is
named by several open pull requests, and a second file would have made this one
contested for no gain.

`check_docs.py --base origin/main`: 0 failures, rules 39,539 / 42,000 bytes,
`AGENTS.md` 81,297 / 84,000 without them. `check_suites.py`: unchanged, no suite
added. Nothing in this pull request affects a test result, so no floor moves.
