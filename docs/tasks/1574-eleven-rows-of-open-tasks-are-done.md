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

1. **The strikes.** Eleven rows, one pull request, no phase and no finding,
   once the rule above it is on `main`: a document-only pull request may strike
   a row whose work is in the tree, when the strike is the only change to it and
   every phase it names has a write-up. The gate a watch runs is `main`'s, so
   the rule has to land before the strikes can.
2. **The reason there were eleven.** A row is struck by the pull request that
   lands its work, in that pull request's own number. When the work lands under
   one number and the strike is impossible — no room in `AGENTS.md`, or the
   clause closes two phases later — no later pull request may strike it. The
   rows then rot, and each one costs an agent an hour. The rule is the mend;
   the audit is the measure of what it was worth.
3. **Whatever else the eleven hold.** Rows 46 and 113 were only spot-checked:
   `clients` exists and `inline-flex` measures right, and neither was tried
   against its whole row.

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
