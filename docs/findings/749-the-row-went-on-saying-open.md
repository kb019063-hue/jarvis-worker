# Finding 749 — the network-fuzzer row went on saying open after the work landed

**Phase:** [`docs/phases/749-the-network-fuzzer-row-is-struck.md`](../phases/749-the-network-fuzzer-row-is-struck.md)
**Task:** [`docs/tasks/688-wire-fuzz-network-into-make-and-ci.md`](../tasks/688-wire-fuzz-network-into-make-and-ci.md)
**Found by:** the landing session's note on #725, and `python3 tools/ci/check_pr.py`

## What was wrong

The row of `AGENTS.md` — "The network fuzzer is not yet a make target or a
sanitizer-run part" — and its file in `docs/tasks/` listed three things as
still open: a `fuzz-network` target, its place in `FUZZ_PARTS`, and the
`ci.yml` step calling it. #725 did exactly those three things and landed, and
changed neither the row nor the file: a pull request changes no file another
open pull request holds, and at the time #725 was written the `Makefile` was
held by #565 and #689. The board therefore went on calling a piece of work
open that was on `main`, and `main`'s own table disagreed with `main`.

## What the finding is

A landed pull request's row is not its record until the row is struck: the
write-up of the work (#725's commit and its CI run) and the state of the board
are two different things, and the second had to be brought in line with the
first. Phase 749 strikes the row's title through, says where the work was
done, and rewrites the task's file with the account of what #725 did — the
target, `FUZZ_NETWORK_FLAGS`, `FUZZ_PARTS`, the `ci.yml` step — in place of the
landing session's placeholder paragraph. Nothing is left open, so the file's
"Still open" block is gone.

## What is still open

Nothing of this task. The strike is the last step of it; the landing session
moves the struck row to `docs/tasks-done.md` at the end of a watch.
