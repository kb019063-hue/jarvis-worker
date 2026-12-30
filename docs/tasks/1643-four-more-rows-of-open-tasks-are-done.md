# Four more rows of "Open tasks" are done, and the table still says open

Found on 29 December 2026, scanning the open rows after #1619 landed: four
rows have nothing left in them, each read whole and probed against the
engine on `6a524dd` (`build/litebird --run-script` pages of my own; answers
below). The strike rule is `AGENTS.md` point 4, enforced by `struck_only`
in `tools/ci/check_pr.py`; #1590 and #1619 are its first two uses.

**Done in #1643** (no phase, no finding: a document-only pull request): the
four rows struck in `AGENTS.md` with phase links only (see the Note), and
this file's own row struck with them. Measured 29 December 2026 on
`6a524dd`; every probe in the table answers as its phases left it.

| row | done in | evidence |
| :--- | :--- | :--- |
| The `Error.prototype.stack` setter does not ask a proxy receiver | Phase 1448 | probe: the setter on a proxy receiver fires the `getOwnPropertyDescriptor` and `defineProperty` traps; the other realm's setter on this realm's `Error.prototype` throws `TypeError` instead of recursing to `RangeError`. The file records the directory at 93/93 |
| A native called from another realm runs in the caller's realm | Phases 1530 and 1585 | probe: a frame-made function called from the page with the page's `JSON.parse` throws the page's `SyntaxError`; with the frame's own `JSON.parse` it throws the frame's. The file's last section says the same, measured at Phase 1585, and that the row awaits a strike rule — which now exists |
| A float, an `overflow` box and an inline-block grow to their lowest float although they have a height of their own | Phase 1183 | probe: a floated box, an `overflow: hidden` box and an inline-block, each `height: 10px` around a 40x30 float, are each 10px high. The file: "Nothing is left open in this row" |
| `AggregateError` exists | Phases 285 and 1330 | probe: `typeof AggregateError` is `function`, `errors` is kept, and `Reflect.construct` with a foreign `newTarget` whose `prototype` is `null` takes that realm's `%AggregateError.prototype%`. The file: "Nothing is open: 25/25" |

One row read whole and not struck: HTTP authentication. Its title's two
exceptions — a prompt and a proxy — were both built (proxy store and routing
in Phases 434, 492 and 679; origin and proxy prompts in 729, 760 and 769;
charset challenges in 1358), and its only named remainder is that `Basic`
stays unnormalized because RFC 7617 does not require normalization. But a
strike must name the phases that landed it, and the row's closing phases
are ten; naming them all at phase-link length puts the row past the
700-byte row limit, and naming a subset would misstate which work closed
it. It stays open for a strike that names them properly, not for want of
the work.

**Still open:** nothing of this task. The four struck rows wait for the
landing session's move to `docs/tasks-done.md`, as every struck row does.
HTTP authentication stays open on its own row, for the reason above.

## Files

`AGENTS.md` (the four strikes and this file's row),
`docs/tasks/1643-four-more-rows-of-open-tasks-are-done.md` (this file)

## Described in

`AGENTS.md`, "The files every pull request changes", point 4 (the strike
rule); `docs/tasks/1574-eleven-rows-of-open-tasks-are-done.md` (#1590) and
`docs/tasks/1619-five-more-rows-of-open-tasks-are-done.md` (#1619), the
first two audits under it; `docs/rules/files.md`, 28 December 2026 entry.

## Note

The strikes preserve each row byte-for-byte outside the strike itself, with
phase links only: `AGENTS.md` weighed 82,970 of its 84,000 bytes without the
waiting rows on 29 December 2026. Every constructed strike passes
`struck_only` against `main`'s checker before it is committed.
Struck in #1643 on that shape.
