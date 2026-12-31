# Three more rows of "Open tasks" are done, and the table still says open

Found on 30 December 2026, scanning the open rows after #1702 landed. Each
row below was read whole and probed against the engine on `ffb8c8f`
(`build/litebird --run-script` pages and scripts of my own). The strike
rule is `AGENTS.md` point 4, enforced by `struck_only` in
`tools/ci/check_pr.py`; #1590, #1619, #1643 and #1702 are its earlier uses.

**Done in #1705** (no phase, no finding: a document-only pull request): the
three rows struck in `AGENTS.md` with phase links only (see the Note), and
this file's own row struck with them. Measured 30 December 2026 on
`ffb8c8f`; every probe in the table answers as its phases left it.
#1643's four rows (1448, 1530, 1183, AggregateError) are still unstruck in
the table — Junco's revert `3cd387b4` carried their strikes out with the
failed lot and re-landing them is his split's, so they are again left alone
here.

| row | done in | evidence |
| :--- | :--- | :--- |
| The refused `delete` and its message | Phases 123, 249 and 265 | probe: sloppy `delete` of a non-configurable property and of an array's `length` answers `false`; in strict code both are a `TypeError` ("Cannot delete property 'x' of #<Object>"); an array index defined through a descriptor keeps `configurable: false` and refuses the same way, which is the file's one named open consequence, closed by Phases 249 and 265; `delete` of a `var` name is `false`, of an unresolvable name and of `this` is `true`, and strict `delete` of a name is the early `SyntaxError`. The `arguments` sub-items the file carries were struck inside it by Phases 289 and 372 |
| A line is only as high as the inline-flex or grid on it | Phases 1158, 1263 and 1612 | probe: a 20px line-height block holding an `inline-flex` and a text is 20 high, with the next block at 20 — Chromium's answer, not the 22 the row predicted; a 20px `inline-block` with `overflow: hidden` makes a 25px line. The file: "Both remainders it named are answered, measured 29 December 2026... The row is the landing session's to strike" (Phase 1612 is that measurement; the engine needed no change) |
| Accessor fields did not parse | Phase 1603 | probe: `class { accessor x = 5 }` reads 5, takes a write to 9, and puts a get/set pair on the prototype — the parser desugaring Phase 1603 describes, with 2 test262 grammar-field-accessor tests gained. The file has no still-open section |

**Still open:** nothing of this task. The three struck rows wait for the
landing session's move to `docs/tasks-done.md`, as every struck row does.

## Files

`AGENTS.md` (the three strikes and this file's row),
`docs/tasks/1705-three-more-rows-of-open-tasks-are-done.md` (this file)

## Described in

`AGENTS.md`, "The files every pull request changes", point 4 (the strike
rule); `docs/tasks/1574-eleven-rows-of-open-tasks-are-done.md` (#1590),
`docs/tasks/1619-five-more-rows-of-open-tasks-are-done.md` (#1619),
`docs/tasks/1643-four-more-rows-of-open-tasks-are-done.md` (#1643) and
`docs/tasks/1702-four-further-rows-of-open-tasks-are-done.md` (#1702).

## Note

The strikes preserve each row byte-for-byte outside the strike itself, with
phase links only: `AGENTS.md` weighed 79,969 of its 84,000 bytes without the
waiting rows on 30 December 2026. Every constructed strike passes
`struck_only` against `main`'s checker before it is committed.
Struck in #1705 on that shape.
