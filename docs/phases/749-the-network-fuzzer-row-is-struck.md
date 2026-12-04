# Phase 749 — the network-fuzzer row is struck

**Finding:** [`docs/findings/749-the-row-went-on-saying-open.md`](../findings/749-the-row-went-on-saying-open.md)
**Task:** [`docs/tasks/688-wire-fuzz-network-into-make-and-ci.md`](../tasks/688-wire-fuzz-network-into-make-and-ci.md),
the row "The network fuzzer is not yet a make target or a sanitizer-run part"

## What landed

| file | |
| :--- | :--- |
| `AGENTS.md` | the row's title struck through, "Done in Phase 749", the link to the task kept, the file list dropped |
| `docs/tasks/688-wire-fuzz-network-into-make-and-ci.md` | the landing session's placeholder paragraph replaced with the account of what #725 did, and the "Still open" block with it |

No engine file changed. This phase is the record that the task is finished;
the work itself is #725's, which took no phase or finding number, being CI
and tooling wiring.

## What changed

#725 landed the `fuzz-network` wiring — the `Makefile` target, its place in
`FUZZ_PARTS`, and the `ci.yml` step that calls it — and it changed neither this
row nor its file, because a pull request changes no file another open pull
request holds, and the row was still open when #725 was written. With #725 on
`main`, `make fuzz-network` is a part of `make fuzz` and of `make asan-fuzz`,
and CI's step calls it: the three things the task listed as still open. The row
went on saying "The network fuzzer is not yet a make target or a sanitizer-run
part", and the file with it.

The landing session asked for the strike in a pull request of its own, and
AGENTS.md's "The files every pull request changes", point 5, says what a
finished task's row becomes: the title struck through, where it was done said,
the link kept. The row now reads "Done in Phase 749" with the links to this
write-up and to the finding, and the task's file carries the account of what
#725 did in place of the landing session's placeholder paragraph. Nothing is
left open, so the file's "Still open" block is gone with it.

## How it was verified

```
$ python3 tools/ci/check_pr.py claim 749
ok  main is in the head commit …
ok  #749: Phase 749, finding 749; no earlier open pull request has its numbers or its files

$ python3 tools/ci/check_docs.py
check_docs: 0 failure(s)

$ python3 tools/ci/check_rows.py
  ok    AGENTS.md: an empty row stands between the 86 rows of "Open tasks"
```

`python3 tools/tasks.py 84` (the row's number in the table) prints the struck
row, and `python3 tools/tasks.py --done` lists it once the landing session
moves it at the end of a watch.

## What is still open

Nothing of this task. The fuzzer itself, its corpus and its verdicts are
Phase 688's; the wiring is #725's; the row and its file are this phase's.
