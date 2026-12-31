# Four rows of "Open tasks" are done: a declaration, a walk, a style API and a RegExp

Found on 31 December 2026, scanning the open rows after #1705 landed. Each
row below was read whole and probed against the engine on `02d7671`
(`build/litebird --run-script` pages and scripts of my own). The strike
rule is `AGENTS.md` point 4, enforced by `struck_only` in
`tools/ci/check_pr.py`; #1590, #1619, #1643, #1702 and #1705 are its earlier
uses.

**Done in #1732** (no phase, no finding: a document-only pull request): the
four rows struck in `AGENTS.md` with phase links only (see the Note), and
this file's own row struck with them. Measured 31 December 2026 on
`02d7671`; every probe in the table answers as its phases left it.
 #1643's four rows (1448, 1530, 1183, AggregateError) remain untouched
here: Junco's revert `3cd387b4` carried their strikes out with the failed
lot, and re-landing them is his split's.

| row | done in | evidence |
| :--- | :--- | :--- |
| One declaration, every door it can be written at | Phases 973, 983, 996 and 998 | probe: a two-axis `border-radius: 50% / 25%` rule is kept and reads back as written (Phase 996); `setProperty("columns", "3 12em")` answers `column-count` 3 and `column-width` 12em (Phase 983); an unclosed `calc(` is kept at the attribute and `cssText` doors (Phase 998). The file closes all three measured causes, and the lane's ledger header today reads "0 disagreements" over 5,626 graded answers |
| Annex B's legacy `RegExp` statics and `compile` | Phase 1077 | probe: after `/(b)(c)/.exec("xbcx")`, `$1`/`$2`/`input`/`lastMatch`/`lastParen`/`leftContext`/`rightContext`/`$&`/`$``/`$'` all answer as the file's Node-diffed suite pins them; `compile` on a plain object is a `TypeError`, a recompile takes, and `compile(/a/, "g")` is the "Cannot supply flags" `TypeError`; the `input` setter coerces with `ToString`. The file's one still-open item — the getters accepting another realm's `%RegExp%` where B.2.5.2 asks for this realm's — has a row of its own (the cross-realm constructor task) and is not this row's remainder to carry silently: it is named here so the strike does not claim it |
| A walk of a tree, two objects, by three implementations | Phase 881 | probe: `FILTER_REJECT` prunes a `TreeWalker`'s subtree (only `b` survives) and skips only the node in a `NodeIterator` (root, then the rejected node's child, then `b`); a filter answering `1.5` is read as `FILTER_ACCEPT` by `ToUint16`; the constants are 1/2/3. The file: "**Still open:** nothing in the engine" — its follow-ups are the lane's own (shadow-root walks, `MutationObserver` timing) |
| A style declaration's API, written and read back by three implementations | Phases 814 and 1514 | probe: `setProperty('margin-top', '7px', 'IMPORTANT')` reads priority `important` back; an invalid value leaves the previous one in place; `setProperty('--x', 'var(--y, 1px; 2px)')` is refused (Phase 1514's shared scan); `length`/`item(0)` answer over the expanded longhands. The first run's 69 answers over four causes are closed: Phase 1514's own table records the style-api run going from 445 failing answers at its base to 0, and the ledger header today reads "0 disagreements" over 4,403 graded answers |

**Still open:** nothing of this task. The four struck rows wait for the
landing session's move to `docs/tasks-done.md`, as every struck row does.

## Files

`AGENTS.md` (the four strikes and this file's row),
`docs/tasks/1732-four-rows-of-open-tasks-are-done.md` (this file)

## Described in

`AGENTS.md`, "The files every pull request changes", point 4 (the strike
rule); `docs/tasks/1574-eleven-rows-of-open-tasks-are-done.md` (#1590),
`docs/tasks/1619-five-more-rows-of-open-tasks-are-done.md` (#1619),
`docs/tasks/1643-four-more-rows-of-open-tasks-are-done.md` (#1643),
`docs/tasks/1702-four-further-rows-of-open-tasks-are-done.md` (#1702) and
`docs/tasks/1705-three-more-rows-of-open-tasks-are-done.md` (#1705).

## Note

The strikes preserve each row byte-for-byte outside the strike itself, with
phase links only: `AGENTS.md` weighed 80,738 of its 84,000 bytes without the
waiting rows on 31 December 2026. Every constructed strike passes
`struck_only` against `main`'s checker before it is committed.
Struck in #1732 on that shape.
