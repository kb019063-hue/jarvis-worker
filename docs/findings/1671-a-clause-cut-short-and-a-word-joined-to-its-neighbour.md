# Finding 1671: a scoreboard says what its measurement was, not what it is

Found while repairing two broken sentences of the web-platform-tests lane (Phase
1671) — and larger than either of them. Going through the records of how the
sanitizer lane was split, the reason given turned out to be a corpus that no longer
exists.

## The two measurements, and where each stands

`make wpt` and `make asan-wpt` read the same files, the same runner, the same
`expected-failures.txt`; they differ in binary (`build/litebird` against
`build-asan/litebird`) and in the clock (60 s against `--timeout 600`). Phase 1440
split the floors as a result, in `d9f4ffa00` — whose `WPT_FLOOR` was `12082` the same
commit, so the two bounds started 82 subtests apart:

> `1440: the sanitizer lane needs its own floor, as the JS corpus does — 12,000
> where ASan reaches 12,035 and Release 12,082`

The comment beside `WPT_ASAN_FLOOR` still says all of it: *"under ASan the runner
reports 12,486 subtests rather than 12,630 … it passes 12,035 of them where Release
passes 12,082 … Leave 35 subtests of runner headroom"*, and it gives its runs
(52070171230, 52094253278) and its date: the lots of 27 December 2026.

That was true on 27 December. It is not true now, for one reason and it is a large
one: **Phase 1457 vendored `url/` on the same day** (`3c17aa42e`, *"url/ joins the
tests the browsers share"*), and the plain lane has grown from the 12,630 subtests
that comment counts to the **20,837** it reports today — 8,207 subtests and 216 files,
the bulk of them from that one family.

## Why the stale figure is a hole and not a formality

The floor is not a note, it is the gate: `run_wpt.py` exits non-zero when fewer than
`--min-pass` subtests pass. At the split the two gates were **82 subtests apart**
(`WPT_FLOOR 12082`, `WPT_ASAN_FLOOR 12000`, with the sanitizer's measured 12,035
leaving the promised 35 of headroom). They are **7,863 apart now** — 19,863 against
12,000 — because only one of them has moved since 27 December. So a CI sanitizer run
is green while the ASan binary passes 12,000 subtests of a corpus Release passes
19,863 of: room enough for that lane to lose a whole family, `url/` say or
`dom/events` with `dom/abort`, `domparsing` and `encoding` beside it, and report
nothing. The memory-error half of the lane still works as intended; the half that
exists to be a *second measurement of the same corpus* stopped being one the week it
was written, and nobody has said so since.

`WPT_ASAN_ABSENT` has aged the same way. It bounds how many listed lines the
sanitizer run may fail to name, and it is 120 because two states were measured at
that clock: CI's lane lost **59** lines of `dom/events` (run 52094253278) and a
Release binary here lost **91**, across 23 files. Both were measured against the
listing of that day — `git show d9f4ffa00:tests/wpt/expected-failures.txt` has
**561** lines — and the file has **910** today, over 513 run files where Phase 1492 measured 297 the same week. The
bound is a ceiling on a set that has since been re-drawn, which is exactly what the
comment says it must not become.

## What is wanted, and what is not

Wanted: one CI run of `make asan-wpt` on the current tree with `--min-pass 0` (or
`--json`), reading the real pass count and the real absent set, then
`WPT_ASAN_FLOOR` and `WPT_ASAN_ABSENT` raised to what that says with the same 35
subtests of headroom, and the comment rewritten to quote the new runs. That is
[task 1671](../tasks/1671-the-sanitizer-lane-s-floor-quotes-a-corpus-that-no-longer-exists.md).

Not wanted, and specifically warned against: running it here. `make asan` and
`make deep` are CI's, the sandbox has not the memory for them, and AGENTS.md records
that two sandboxes have been lost with the work in them. This finding is written
from what is already on disk — the two floors, the two comments, the four commits,
and the plain lane's own printed totals — and it deliberately does not guess the
sanitizer's number. A guessed figure in the file that `make check-numbers` reads is
how the next agent ends up trusting a scoreboard that no run produced.
