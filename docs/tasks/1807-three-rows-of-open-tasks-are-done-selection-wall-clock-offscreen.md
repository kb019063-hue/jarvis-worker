# Three rows of "Open tasks" are done: a selection, a wall clock and an offscreen canvas

Found on 1 January 2027, scanning the open rows after #1783 landed. Each
row below was read whole and probed against the engine on `01681e5`
(`build/litebird --run-script` pages and scripts of my own; the Date probe
under `TZ=America/New_York`). The strike rule is `AGENTS.md` point 4,
enforced by `struck_only` in `tools/ci/check_pr.py`; #1590, #1619, #1643,
#1702, #1705, #1732, #1743 and #1783 are its earlier uses.

**Done in #1807** (no phase, no finding: a document-only pull request): the
three rows struck in `AGENTS.md` with phase links only (see the Note), and
this file's own row struck with them. Measured 1 January 2027 on
`01681e5`; every probe in the table answers as its phases left it.
 #1643's rows
still open in the table (1448 and the two 1530s) remain untouched here:
Junco's revert `3cd387b4` carried their strikes out with the failed lot,
and re-landing them is his split's.

| row | done in | evidence |
| :--- | :--- | :--- |
| A selection, its anchor and its focus | Phases 894, 911 and 918 | probe: `Selection.extend()` exists and moves the focus (collapse at 0, extend to 5 answers anchor 0, focus 5, text "hello"); a backwards `setBaseAndExtent(8, 2)` keeps anchor 8 and focus 2, and `collapseToStart()` lands on 2; an empty selection's `type` is `None`. The file's two causes — the missing `extend()` and the backwards anchor/focus — are Phase 918's and Phase 911's, and the lane's ledger is empty at 4,239 graded answers; its remaining gaps (shadow-root selections, `user-select`) are none of them object-model questions, as the file says |
| A local Date wall clock the zone skips or repeats takes the offset from before the transition | Phases 615 and 1377 | probe (America/New_York): the repeated 2017-11-05 01:30 takes UTC-4 (240 minutes, the first occurrence, §21.4.1.9); the skipped 2017-03-12 02:30 comes back as 03:30 EDT; a July `toString()` prints "(Eastern Daylight Time)" from the engine's own table. The file's still-open list is bounds, not wrong answers: the offset still comes from the C library (measured Chromium-equal on every sampled instant), names before 1800 stand at the table's bound, an unknown `TZ` falls back to the abbreviation, and `Intl` names are out of this row's scope |
| Offscreen restore leaves stale colour, width and composite mirrors | Phases 1043 and 1209 | probe: the file's own example answers `#ff0000` after save/restore; `lineWidth` 7 and `globalCompositeOperation` "multiply" likewise restore; an invalid `lineWidth` assignment is ignored (7 stands); a converted width (`true` → 1) saves and restores as 1. Phase 1043 repaired the restored paint identities and Phase 1209 the ordinary mirrors; Phases 1246, 1287 and 1319 refined the setters and width conversion behind them, and are named in the task file. The still-open list (wide-gamut paint, `currentColor` serialisation, broader canvas semantics) sits outside this row's slice, as the file says |

**Still open:** nothing of this task. The three struck rows wait for the
landing session's move to `docs/tasks-done.md`, as every struck row does.

## Files

`AGENTS.md` (the three strikes and this file's row),
`docs/tasks/1807-three-rows-of-open-tasks-are-done-selection-wall-clock-offscreen.md` (this file)

## Described in

`AGENTS.md`, "The files every pull request changes", point 4 (the strike
rule); `docs/tasks/1574-eleven-rows-of-open-tasks-are-done.md` (#1590),
`docs/tasks/1619-five-more-rows-of-open-tasks-are-done.md` (#1619),
`docs/tasks/1643-four-more-rows-of-open-tasks-are-done.md` (#1643),
`docs/tasks/1702-four-further-rows-of-open-tasks-are-done.md` (#1702),
`docs/tasks/1705-three-more-rows-of-open-tasks-are-done.md` (#1705),
`docs/tasks/1732-four-rows-of-open-tasks-are-done.md` (#1732),
`docs/tasks/1743-four-rows-of-open-tasks-are-done-dispatch-forms-refusals-inline.md` (#1743) and
`docs/tasks/1783-five-rows-of-open-tasks-are-done-backgrounds-properties-rectangle-pseudo-canvas.md` (#1783).

## Note

The strikes preserve each row byte-for-byte outside the strike itself, with
phase links only: `AGENTS.md` weighed 76,803 of its 84,000 bytes without the
waiting rows on 1 January 2027. Every constructed strike passes
`struck_only` against `main`'s checker before it is committed.
Struck in #1807 on that shape.
