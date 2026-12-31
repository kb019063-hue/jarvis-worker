# Four rows of "Open tasks" are done: a dispatch, a form, a refusal and an inline background

Found on 31 December 2026, scanning the open rows after #1732 landed. Each
row below was read whole and probed against the engine on `9401931`
(`build/litebird --run-script` pages and scripts of my own, plus one
`--render-png` pixel count). The strike rule is `AGENTS.md` point 4,
enforced by `struck_only` in `tools/ci/check_pr.py`; #1590, #1619, #1643,
#1702, #1705 and #1732 are its earlier uses.

**Done in #1743** (no phase, no finding: a document-only pull request): the
four rows struck in `AGENTS.md` with phase links only (see the Note), and
this file's own row struck with them. Measured 31 December 2026 on
`9401931`; every probe in the table answers as its phases left it.
 #1643's four rows (1448, 1530,
1183, AggregateError) remain untouched here: Junco's revert `3cd387b4`
carried their strikes out with the failed lot, and re-landing them is his
split's.

| row | done in | evidence |
| :--- | :--- | :--- |
| An inline box's background colour is painted over its line box, and a gradient on it is not painted | Phases 1106, 1153 and 1497 | probe (pixels): in a 30px line box at `font: 16px monospace`, a span's green background covers rows 5 to 23 — the font's 19-row content area, Chromium's column in the file's table — and a hard-stop red/blue gradient paints both halves over the same band. The file's H1 already reads "done in Phase 1153"; Phase 1497 measured the wrapped-strip remainder. The family's remainders it names (a real inline element's `url()` picture, `repeating-linear-gradient`) have tasks and rows of their own |
| A dispatch, its three phases and its listeners | Phase 925 | probe: capture runs outside-in and bubble inside-out with a capture listener before a bubble one at the target; `stopPropagation` ends the walk but not the target's list; `{once: true}` fires once across a redispatch; dispatching an event from inside its own dispatch is an `InvalidStateError`; `CustomEvent` carries its detail. The lane records 4,448 graded answers with 0 disagreements and an empty ledger on purpose; its still-open list is questions the lane cannot grade (the references disagree, or no platform), not engine debt |
| A form's state, its validity and its data | Phases 945, 992, 1020, 1336, 1436 and 1478 | probe: a required empty control is `valueMissing` and `checkValidity()` false; `1e-324` against `min`/`step` `1e-323` is both `stepMismatch` and `rangeUnderflow` (Phase 1478's Decimal judging, Chromium's answer); `FormData` off a form reads its named control; `reset()` restores `defaultValue`; `validationMessage` answers Chromium's sentence. The lane's ledger is empty at 4,389 graded answers, and the file's later growth phases (sanitisers 992, `datalist` 1020, file input and the firing `formdata` event 1336, the messages 1436, Decimal flags 1478) each measured and closed the then-open list |
| When a DOM call throws, and with what | Phase 969 | probe: `removeChild` of a missing node is a `NotFoundError` DOMException, code 8; a bad selector a `SyntaxError`, code 12; `createElement("")` an `InvalidCharacterError`, code 5; `appendChild` of an ancestor a `HierarchyRequestError`, code 3 — name, DOMException-ness and legacy code all as the lane grades them — while `insertBefore(node, null)` appends and `getElementsByTagName('')` answers an empty list. 4,426 graded answers, 0 disagreements; its still-open items each need a platform the two references do not both have |

**Still open:** nothing of this task. The four struck rows wait for the
landing session's move to `docs/tasks-done.md`, as every struck row does.

## Files

`AGENTS.md` (the four strikes and this file's row),
`docs/tasks/1743-four-rows-of-open-tasks-are-done-dispatch-forms-refusals-inline.md` (this file)

## Described in

`AGENTS.md`, "The files every pull request changes", point 4 (the strike
rule); `docs/tasks/1574-eleven-rows-of-open-tasks-are-done.md` (#1590),
`docs/tasks/1619-five-more-rows-of-open-tasks-are-done.md` (#1619),
`docs/tasks/1643-four-more-rows-of-open-tasks-are-done.md` (#1643),
`docs/tasks/1702-four-further-rows-of-open-tasks-are-done.md` (#1702),
`docs/tasks/1705-three-more-rows-of-open-tasks-are-done.md` (#1705) and
`docs/tasks/1732-four-rows-of-open-tasks-are-done.md` (#1732).

## Note

The strikes preserve each row byte-for-byte outside the strike itself, with
phase links only: `AGENTS.md` weighed 82,217 of its 84,000 bytes without the
waiting rows on 31 December 2026, so this bundle was kept to four short
rows. Every constructed strike passes `struck_only` against `main`'s
checker before it is committed.
Struck in #1743 on that shape.
