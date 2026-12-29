# Eleven rows of "Open tasks" are done, and the table still says open

**Eleven rows of "Open tasks" are done, and the table still says open**, found
on 28 December 2026 on `fe1c678` by an agent that spent its first hour on four
of them before finding one that was not finished.

`python3 tools/tasks.py` is the only list an agent has to choose from, and it
said 137 open of 151. Eleven of those have nothing left in them:

**Done in #1590** (no phase, no finding: a document-only pull request): the
eleven audited whole on 29 December 2026 — eight are done and struck in
#1590 (rows 57, 90, 113, 118, 120, 121, 149, 150); three are not done and
stay open (46, 116, 117). The rule that permits the strikes landed earlier
in #1574; the audit, with probes, is at the end of this file.

| row | nothing is left of it because | how it was checked |
| :--- | :--- | :--- |
| 57 `Date`'s GMT and UTC names | Phase 566 | the row's Note: closed for alias identity; the rest are other rows |
| 90 a layered `background`, a `border-image` shorthand | Phases 963 and 1522 | its own file says so on both halves |
| 113 `inline-flex`/`inline-grid` sizing | Phases 848 and 1276 | `<span style="display:inline-flex"><span>x</span></span>` in a 500px block is `6.02x12`, not 500 |
| 116 a float inside an inline box | Phase 1292's family | the float has its `20x50` rectangle and the text beside it moves |
| 117 the widest word | Phase 1164 | `longest_word_width` measures with `FontRenderer`; no 0.55em estimate is left |
| 118 an inline generated box collapses `pre` text | Phase 1217 | "Still open: nothing of this row's question" |
| 120 a grid container's raw text at `line-height` | Phases 1135 and 1276 | `<div style="display:grid"><span style="line-height:40px">x</span></div>` is `800x40`, `display: block`, `offsetWidth` 800 (Chromium 158: 40) |
| 121 an inline box's rectangle | Phases 1212, 1253 and 1422 | its own two probes agree with Chromium; the short-line clause is Phase 1402's row |
| 149 a private name minted in another realm | Phase 1490 | one process-wide serial; the ten realm cases pass |
| 150 a field named `get`/`set` before a generator | Phase 1510 | the lookahead; the two grammar cases pass |
| 46 service workers, step 5 | Phase 1497 | `clients.matchAll`, `clients.get`, `clients.claim` and `postMessage` are defined in `ServiceWorker.cpp` |

Rows 118 and 121 say in their own files that their strike "waits for room" in
`AGENTS.md`. There is room: 77,281 of 80,000 bytes.

**Still open:** nothing of this task. Rows 46, 116 and 117 stay open under
their own rows, with what is left in their files; the eight struck rows wait
for the landing session's move to `docs/tasks-done.md`, as every struck row
does.

## Files

`AGENTS.md` (the rule in "The files every pull request changes", point 4, and
this row), `tools/ci/check_pr.py` (`struck_only`, `landed_phases`, the case in
`rows_of_others`, and four self-test cases), `docs/rules/files.md` (why).

## Described in

`AGENTS.md` → "The files every pull request changes", points 4 and 5; #1562
(closed, empty, with this audit as its comment); #609, 30 November 2026, which
is why a row is not rewritten by a number replaced through the whole file.

## Note

Check a row against the engine before claiming it: `build/litebird
--run-script <js> <page>` answers `getBoundingClientRect` in a page of one's
own, and `python3 tools/tasks.py N` prints the row's whole file, where the
clause that closed and the phase that closed it are usually named already.


## The audit of 29 December 2026 (#1590, Bracken)

Whole-row, on `786f5e22e` (the tree #1590 branched from): each row's own file
read to its last still-open paragraph, code read where the file names it, and
layout claims probed in `build/litebird --run-script` pages of my own
(markups and answers below). Verdicts:

Strike-ready — nothing left of the row, phases to name:

| row | phases | evidence |
| :--- | :--- | :--- |
| 57 `Date` GMT/UTC | 566 | one function object installed under both names (`BuiltinsDate.cpp:937-938`); probe `toGMTString === toUTCString` is `true` |
| 90 layered `background` | 963, 1522 | its file: both halves done, background measured word-for-word 28 December; probe at `--url=http://example.test/dir/index.html` reads the layered absolute form;
| | | `border-image: inherit` — the door Phase 1522 left (its write-up, lines 73-75) —
now answers the parent's composed value: probed here 29 December 2026 (child and
parent both `url("http://example.test/dir/p.png") 30 / 1 / 0 repeat`), and by Solis
against Chromium 158 the same day |
| 113 `inline-flex` sizing | 848, 1181, 1276 | probes now match Chromium where the file's last measurement did not: `<div style="display:inline-flex"><span>s</span></div>` in `10px/12px` monospace is `6.02x12` (the file's still-open height was 12.5 on 17 December), and the span-host case in a 500px block is `6.02x12` |
| 118 generated `pre` | 1217 | its file: "nothing of this row's question" remains |
| 120 grid raw text | 1135, 1276 | probe: `<span style="line-height:40px">` in a grid is `800x40`, `display` blockified (Phase 1276, whose file claims the grid item) |
| 121 inline rectangle | 1212, 1253, 1422 | its file: the short-line clause is Phase 1402's own row and `Range` rects Phase 1387's; nothing of this row's question remains |
| 149 private names | 1490 | one process-wide `static inline std::atomic<uint64_t>` serial (`JsInterpreter.hpp:1341`) |
| 150 `get`/`set` field | 1510 | probe: `class A { get\n*a() {} }` parses, the one-line spelling throws `SyntaxError`, as Node |

Not done — striking these would repeat the first audit's error:

| row | what remains | evidence |
| :--- | :--- | :--- |
| 46 service workers | step 5 messaging and step 6 persistence | `ServiceWorker.cpp`'s own head: "Messages and clients.matchAll (step 5) and persistence (step 6) are not here: registrations live for the process"; `clients.claim/matchAll/get/openWindow` do exist (lines 1212-1240) but there is no service-worker `postMessage` and no disk persistence. The first audit's "Phase 1497" is the wrapped-gradient-strip phase, not clients |
| 116 float in an inline box | a direct float counted in a shrink-to-fit width; narrow-host float placement | probe: `inline-block` holding `<i style="float:left;width:20px;height:10px"></i>one two` reads 87.43 wide against Chromium's 57.81. The separate-inline-elements width item is fixed (28.9 against 28.91) and the main case reads 77.8x20 as Phase 1196 left it. The first audit's "Phase 1292's family" is the BigInt phase; this row's is 1196 |
| 117 widest word | a hyphen (and CJK) still not a break opportunity; `break-word` placement | probe: `aaaa-bbbb` in a 60px `16px/20px` monospace box is one 20px line here; Chromium breaks after the hyphen (40px). The 0.55em estimate itself is gone — `longest_word_width` measures with the font — but the row's file tracks the breaker half under this row |

The budget arithmetic, measured 29 December 2026: `AGENTS.md` is 79,967 of
80,000 bytes without the waiting rows (33 left). The eight strikes in their
canonical form (`~~` title, the Done-in naming, phase and finding links, the
rest of each row byte-for-byte, which is what `struck_only` accepts — all
eight constructed rows pass it against `main`'s checker) add 2,423 bytes;
with phase links only, 1,304. Fifteen struck rows totalling 5,570 bytes stand
in the table awaiting the landing session's move to `docs/tasks-done.md` at a
watch's end: after that move the canonical strikes fit with room to spare.
Until then the strikes wait, as rows 118 and 121's did for room before them —
but now the reason is measured, the ready eight are named with their phases,
and nobody need spend an hour rediscovering them.

The strikes landed the same day, in #1590, on the person's word:
`AGENTS_BUDGET` in `tools/ci/check_docs.py` raised from 80,000 to 82,000
(measured: 79,967 without the waiting rows before, 81,293 after —
the eight strikes and this file's own row), and the eight rows struck with
phase links only, because the canonical phase-and-finding form puts rows
113, 149 and 150 over the 700-byte row limit (`check_rows.ROW_LIMIT`):
757, 740 and 725 bytes, against 497, 643 and 639 with phase links. Each
struck row passes `struck_only` against `main`'s checker, and
`rows_of_others` for #1590 reports no other row changed. The struck rows
stand in the table until the landing session moves them, as the fifteen
older ones do.
