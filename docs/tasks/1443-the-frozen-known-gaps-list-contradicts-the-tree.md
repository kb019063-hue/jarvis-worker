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
`dom/nodes`, `domparsing` and `encoding` across 103 files". The published figure
is 10,136 / 10,390 across 208 files over **five** directories (`docs/metrics.json`,
`wpt`, measured 25 December 2026, after Phase 1434). It cannot be refreshed in
place: the `dom/nodes` + `domparsing` + `encoding` subset that the clause names is
recorded nowhere, so a correction needs a run that reports the subset, not the
five-directory total.

**Amended by #1458.** Items 1, 4, 8 and 9 now say what the tree shows, each with
the phase that closed the older claim, and each naming what stays open in those
words rather than dropping it: `multicol` and the bound of the GSUB/GPOS shaping
that exists; the two known leaks, `ASAN_OPTIONS=detect_leaks=0`, event-loop turn
safe points and incremental collection; the differential's real defects (marked
Hebrew and marked Arabic output order, combining Latin not composed, Devanagari
unsupported, no CFF2 instancing beyond the default master); and, in item 9, the
fact that `make wpt` has not measured three directories since Phase 1389.

**Still open:** the subset figure itself. Item 9 now publishes the ledger's
five-plus-directory figure with its command and date instead of the old
three-directory one, because no run reports the `dom/nodes` + `domparsing` +
`encoding` subset on its own and a number typed under a boundary the suite no
longer has is not a measurement. Getting it means a `make wpt` run that prints
per-directory totals — which is a tooling change to `tools/conformance/run_wpt.py`
and a new row in `docs/metrics.json`, not a sentence in a frozen document.

**Also open, and found on the way:** `docs/metrics.json`'s `wpt` row was measured
on 25 December 2026, and #1389 vendored `streams/` and `fetch/api/response/`
after it, so the published 10,136 / 10,390 across 208 files is the last measure
rather than the tree's present size. `make metrics` at the end of a watch is the
one to settle that; nothing was typed here.

## Files

`ARCHITECTURE.md` lines 406, 432, 438, 461, 465, 470. Evidence read here:
`tools/reference/diff_reference.py` and `tools/real_pages/reference.cjs` for the
two reference builds; `Makefile:519` and `Makefile:1223`;
`src/render/Woff2Decoder.cpp`; `src/render/FontRenderer.cpp:1816`;
`tools/shaping/README.md`; `docs/metrics.json`.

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
`make metrics` job. Item 9's subset figure needs a run before it can be written;
do not type a five-directory total into a three-directory sentence.
