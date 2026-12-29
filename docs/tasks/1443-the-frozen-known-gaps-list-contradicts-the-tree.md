# `ARCHITECTURE.md`'s Known gaps contradicts the tree in four clauses

**`ARCHITECTURE.md`'s Known gaps contradicts the tree in four clauses.** Section 8,
"Known gaps (the honest list)", is the list an agent reads to know what the
engine cannot do. Four of its clauses say something is missing that the tree
already has, and each was closed by a numbered phase whose write-up is in
`docs/phases/`. They were not wrong when written; nothing carried them out
afterwards, because the document is frozen.

**Item 1 (`ARCHITECTURE.md:406`).** "Still missing: multicol, `direction` and
`unicode-bidi`". `direction` and `unicode-bidi` reached the cascade and the line
in [Phase 468](../phases/468-direction-and-unicode-bidi-reach-the-cascade-and-the-line.md),
and the algorithm itself is measured by `make bidi-conformance` at 861,948 /
861,948 of Unicode's own suites (Phase 109), which `README.md` publishes.
`multicol` is genuinely still open — it is Tier 2 of `ROADMAP.md`. So the clause
is half stale, which is worse than wholly stale: a reader cannot tell which half.

**Item 4 (`ARCHITECTURE.md:432`, `:438`).** "runs only when a script calls `gc()`
or the shell's heap view is opened; a long-running page grows until then", and
"no leak audit has been done since the engine was rebuilt". Collection is
automatic at the statement and bytecode safe points since
[Phase 145](../phases/145-automatic-garbage-collection.md) (finding 150), which
`README.md` publishes with its measurement: peak RSS on
`for (var i = 0; i < 400000; i++) o = { a: i }` fell 412.4 → 18.1 MiB. The leak
audit ran through Phases 415, 430, 522 and 792 and `ROADMAP.md` records it closed
in Phase 522. What *is* still true is the sentence between them — leak detection
is switched off in `make asan` (`Makefile:519`, `ASAN_OPTIONS=detect_leaks=0`,
with its reason at `Makefile:1223`) — and what is open is the native-capture and
pending-timer leaks Phase 145 names, plus incremental collection.

**Item 8 (`ARCHITECTURE.md:461`, `:465`).** "TrueType `.ttf` rendering has no
`@font-face`", "Webfont downloads (`@font-face`, WOFF/WOFF2) and complex-script
shaping are not implemented", "Arabic letters are drawn unjoined". `@font-face`
landed in [Phase 74](../phases/74-font-face-brings-the-font-with-the-page.md),
WOFF 1 in Phase 652, `unicode-range` in 656, CFF in 995, CID-keyed CFF in 1042
and CFF2 in 1097 — and a WOFF2 decoder is in the tree at
`src/render/Woff2Decoder.cpp` with its header
`include/litebird/render/Woff2Decoder.hpp`. Shaping is not absent either:
`TrueTypeFont::load_ligatures` reads GSUB (`src/render/FontRenderer.cpp:1816`,
reached from `src/render/BitmapRenderer.cpp:591`), and the HarfBuzz differential's
first measurement (`tools/shaping/README.md`, 20 November 2026) records
**unmarked Arabic as an exact match** with HarfBuzz 12.1.0. The differential's
real findings — marked Hebrew and marked Arabic differ in output order,
combining Latin is not composed, Devanagari is unsupported — are the honest form
of this clause, and none of them is "not implemented".

**Item 9 (`ARCHITECTURE.md:470`).** "and 7,968 of the 8,009 subtests of
`dom/nodes`, `domparsing` and `encoding` across 103 files". The figure published
when #1458 amended the clause was 10,136 / 10,390 across 208 files over **five**
directories (`docs/metrics.json`, `wpt`, measured 25 December 2026, after Phase
1434). It could not be refreshed in place: the `dom/nodes` + `domparsing` +
`encoding` subset that the clause named was recorded nowhere, so a correction
needed a run that reported the subset, not the five-directory total.

**Amended by #1458.** Items 1, 4, 8 and 9 now say what the tree shows, each with
the phase that closed the older claim, and each naming what stays open in those
words rather than dropping it: `multicol` and the bound of the GSUB/GPOS shaping
that exists; the two known leaks, `ASAN_OPTIONS=detect_leaks=0`, event-loop turn
safe points and incremental collection; the differential's real defects (marked
Hebrew and marked Arabic output order, combining Latin not composed, Devanagari
unsupported, no CFF2 instancing beyond the default master); and, in item 9, the
fact that `make wpt` has not measured three directories since Phase 1389.

**Done in #1479**, no phase and no finding: `run_wpt.py` now prints pass, total
and file counts for every test directory, including its subdirectories, and
writes the same rows as `directories` with `--json`. A full `make wpt` run on
#1479's reconciliation merge commit `d17ab64` (with main `c0e53f9`) measured
`dom/nodes` 5,053 / 5,053 in 60 files, `domparsing` 406 / 413 in 27, and
`encoding` 3,211 / 3,211 in 44 (including `encoding/streams`): **8,670 / 8,677
across 131 files**, with seven listed failures and none unlisted, unchanged
from the 27 December measurement on `813460576`. The same run's overall result
was **19,030 / 20,137 across 507 files** (1,107 listed, 0 unlisted). This
tooling-only pull request records the known-gaps result as `wpt_known_gaps`;
the existing `wpt` row remains main's dated 28 December scoreboard measurement
(**19,030 / 20,137**). The global scoreboard, README and Makefile remain at
main's landing-reconciled values and are not changed by this pull request.

**Still open:** nothing in this measurement task. A later suite or engine
change needs a fresh run before its figures are changed; no unmeasured total is
copied into the frozen document.

## Files

`ARCHITECTURE.md` lines 406, 432, 438, 461, 465, 470. Evidence read here:
`tools/reference/diff_reference.py` and `tools/real_pages/reference.cjs` for the
two reference builds; `Makefile:519` and `Makefile:1223`;
`src/render/Woff2Decoder.cpp`; `src/render/FontRenderer.cpp:1816`;
`tools/shaping/README.md`; `tools/conformance/run_wpt.py`; `docs/metrics.json`.

## Described in

[Phase 468](../phases/468-direction-and-unicode-bidi-reach-the-cascade-and-the-line.md),
[Phase 145](../phases/145-automatic-garbage-collection.md),
[Phase 74](../phases/74-font-face-brings-the-font-with-the-page.md),
Phase 522, Phase 652, Phase 995, Phase 1042, Phase 1097, and
[PR #1443](../../BROWSING-HANDOFF.md), which named the two reference browsers;
`docs/rules/notice.md` for why the file is frozen.

## Note

`docs/rules/files.md` leaves a number without a marker as history, and the two
frozen documents carry no markers — so this is a request to amend history on
purpose, with the phase that supersedes each clause beside it, and not a
`make metrics` job. Item 9's subset figure was measured by #1479 rather than
inferred from the five-directory total; a later correction needs its own run.
