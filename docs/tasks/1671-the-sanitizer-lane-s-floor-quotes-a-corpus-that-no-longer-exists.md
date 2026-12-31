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

**Still open.**

1. One CI run of the sanitizer lane reading what it actually reports:
   `make asan-wpt` with `--min-pass 0`, or with `--json`, on a head that has `main`
   in it. `--max-absent-listing 0` on the same run prints which listed lines the
   600 s clock never reaches, and `--timeout 600` is what the lane itself uses.
2. `WPT_ASAN_FLOOR` raised to that pass count minus the headroom the comment argues
   for, and `WPT_ASAN_ABSENT` raised above the absent set with the same room —
   both bounds are ceilings on a measurement, not targets, which is what their
   comments say.
3. The comment rewritten to quote the new runs (run ids and dates, as now), because
   its whole argument is its provenance. `docs/metrics.json`'s `wpt` note and
   `tests/wpt/README.md` carry the same figures and need the same pass; the note
   already says the Makefile comment is what to read.
4. The same question for `JS_ASAN_FLOOR`, which the split was modelled on: is it
   measured against today's `js/` corpus or the one of its own 27 December?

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
