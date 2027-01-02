# The sanitizer lane's floor quotes a corpus that no longer exists

`WPT_ASAN_FLOOR` is 12,000 and its comment says so at length: *"under ASan the
runner reports 12,486 subtests rather than 12,630 … it passes 12,035 of them where
Release passes 12,082 … Leave 35 subtests of runner headroom."* Every figure in that
sentence is from CI's lots of 27 December 2026 (`d9f4ffa00`, Phase 1440's split).
`url/` joined the same day (`3c17aa42e`, Phase 1457), and the plain lane now reports
**20,837 subtests in 513 files, 19,863 passing**.

So the two gates that started **82 subtests apart are 7,863 apart**: the sanitizer
lane can lose a whole family — `url/`, or `dom/events` with `dom/abort`,
`domparsing` and `encoding` beside it — and `make asan-wpt` still exits 0.
`WPT_ASAN_ABSENT` 120 has aged the same way: it was set from a lane that lost 59
listed lines (run 52094253278) and a Release binary that lost 91, both against the
**561**-line listing of that day, and `expected-failures.txt` has **910** lines now, over 513 run files where Phase 1492 counted 297 the same week.

**Done in #1794.** One CI run read what the sanitizer lane actually reports
(run 53077084922, 1 January 2027, on `01681e5b8` — the head of `main` after
#1715 landed — with the floors raised past any count so the failure's
annotations carried the summary lines, job logs being on a host a sandbox
cannot reach): the sanitizer build reads **20,281 of 20,712** subtests in 521
files, 431 listed subtests named and 91 listed lines unnamed at the 600 s
clock, where the plain lane reads 20,328 of 20,856 here. `WPT_ASAN_FLOOR` is
20,246 — the pass count minus the 35 of headroom the comment argues for — and
`WPT_ASAN_ABSENT` stays 120: 91 is the same figure Phase 1525 measured on a
Release binary at this clock, so the bound keeps its 29 lines of room over the
larger figure it has always quoted. The Makefile comments beside the two
bounds, `tests/wpt/README.md`'s two passages and `docs/metrics.json`'s `wpt`
note now quote run 53077084922 and its date. `JS_ASAN_FLOOR` was indeed
measured against its own 27 December corpus of 1,149 cases: today's is 1,203
cases in 30 files, the sanitizer build reads all 1,203 in the same run as
Release does here, and the floor is 1,202, one case under.

**Not open here:** running any of it in a sandbox. `make asan` is CI's, the machine
has not the memory, and AGENTS.md records two sandboxes lost that way. A repair of
this file is measured in CI or not at all — see
[finding 1671](../findings/1671-a-clause-cut-short-and-a-word-joined-to-its-neighbour.md)
for why no number was guessed in the meantime.

## Files

`Makefile` (`WPT_ASAN_FLOOR`, `WPT_ASAN_ABSENT` and the comments above them),
`.github/workflows/ci.yml`, `docs/metrics.json`, `tests/wpt/README.md`.

## Described in

[phase 1671](../phases/1671-the-scoreboard-s-prose-carried-two-breaks-from-in-place-edits.md),
[finding 1671](../findings/1671-a-clause-cut-short-and-a-word-joined-to-its-neighbour.md).

## Note

The plain lane's own print is the starting point — it took 27 s here, with the binary built:
`make wpt` → `Web Platform Tests: 19863/20837 subtests pass in 513 files`.
