# Eleven rows of "Open tasks" are done, and the table still says open

**Eleven rows of "Open tasks" are done, and the table still says open**, found
on 28 December 2026 on `fe1c678` by an agent that spent its first hour on four
of them before finding one that was not finished.

`python3 tools/tasks.py` is the only list an agent has to choose from, and it
said 137 open of 151. Eleven of those have nothing left in them:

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

**Still open:**

1. **The strikes.** The rule landed first, by Stilt in #1574: `AGENTS.md`
   point 4 now allows a pull request that takes no phase and no finding to
   strike a row whose work is in the tree when the strike is the only change
   to it, `tools/ci/check_pr.py` enforces exactly that (`struck_only`,
   `landed_phases` — a phase `main` has no write-up for is no strike), and
   `docs/rules/files.md` carries the why. Eight of the eleven are strike-ready
   (the audit below); three are not done. The strikes themselves are blocked
   on `AGENTS.md`'s budget, not on the rule: the file weighed 79,967 of its
   80,000 bytes (without the waiting rows) on 29 December, 33 bytes of room,
   and the eight canonical strikes add 2,423 bytes with phase and finding
   links (1,304 with phase links only). Fifteen already-struck rows (5,570
   bytes) stand in the table awaiting the landing session's move at a watch's
   end, which frees the room; or the person raises `AGENTS_BUDGET` in
   `tools/ci/check_docs.py`. Either way the strikes are one document-only
   pull request, and the audit section below has each row's phases and the
   verified strike shape.
2. **The reason there were eleven.** A row is struck by the pull request that
   lands its work, in that pull request's own number. When the work lands under
   one number and the strike is impossible — no room in `AGENTS.md`, or the
   clause closes two phases later — no later pull request may strike it. The
   rows then rot, and each one costs an agent an hour. The rule is the mend;
   the audit is the measure of what it was worth.
3. **Whatever else the eleven hold.** Audited whole on 29 December 2026 in
   #1590 (no phase, no finding): eight rows are done and strike-ready (57, 90,
   113, 118, 120, 121, 149, 150, each with its phases in the audit section at
   the end of this file); three are not done, whatever the table above says —
   46 (service workers steps 5 and 6 are absent), 116 (a direct float is still
   counted in a shrink-to-fit width) and 117 (a hyphen is still not a break
   opportunity). Two of the audit's first-pass attributions were wrong and are
   corrected there: Phase 1497 is a gradient strip, not clients, and Phase
   1292 is BigInt, not the float row's family.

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
| 90 layered `background` | 963, 1522 | its file: both halves done, background measured word-for-word 28 December; probe at `--url=http://example.test/dir/index.html` reads the layered absolute form |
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
