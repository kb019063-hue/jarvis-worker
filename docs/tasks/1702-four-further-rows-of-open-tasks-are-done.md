# Four further rows of "Open tasks" are done, and the table still says open

Found on 30 December 2026, scanning the open rows after #1643 merged and
Junco's revert of the failed lot (`3cd387b4`, which restored a pre-lot tree
and carried #1643's four strikes out with it — re-landing those is the
landing session's split, so this bundle strikes different rows). Each row
below was read whole and probed against the engine on `2b67d6f`
(`build/litebird --run-script` pages of my own). The strike rule is
`AGENTS.md` point 4, enforced by `struck_only` in `tools/ci/check_pr.py`;
#1590 and #1619 are its first two uses.

**Done in #1702** (no phase, no finding: a document-only pull request): the
four rows struck in `AGENTS.md` with phase links only (see the Note), and
this file's own row struck with them. Measured 30 December 2026 on
`2b67d6f`; every probe in the table answers as its phases left it.

| row | done in | evidence |
| :--- | :--- | :--- |
| A `Path2D` preserves all four `roundRect` radii | Phases 443, 454 and 466 | probe: an empty radius sequence is a `RangeError` on both the direct and the `Path2D` route, a negative radius is a `RangeError`, and four radii record without throwing; the geometry itself is suite 443's pixel comparisons. The file's only still-open line is the absence of a flattened-path cache, which is a speed, not a wrong answer |
| `roundRect` preserves elliptical corner radii | Phases 454, 466 and 475 | probe: an elliptical pair records on both routes without throwing; suite 454 holds the geometry against hand-built `ellipse()` paths in both orientations. The file: "no other limitation from this radius-geometry task is known" |
| A `JSON.parse` reviver is told the text it read | Phase 405 | probe: a reviver returning `JSON.rawJSON(c.source)` for a number writes `1e1000` back out as `{"a":1e1000}`, and the root value over `' 1 '` is handed the trimmed source `"1"`. The file: "nothing in the source map" is still open |
| Canvas shadows exist | Phases 391, 557, 677 and 700 | probe: `shadowColor`, `shadowBlur`, `shadowOffsetX/Y` set and read back; the cast pixels are suites 391, 557, 677 and 700's, all in the tree. The file: "**Still open:** nothing" |

**Still open:** nothing of this task. The four struck rows wait for the
landing session's move to `docs/tasks-done.md`, as every struck row does.

## Files

`AGENTS.md` (the four strikes and this file's row),
`docs/tasks/1702-four-further-rows-of-open-tasks-are-done.md` (this file)

## Described in

`AGENTS.md`, "The files every pull request changes", point 4 (the strike
rule); `docs/tasks/1574-eleven-rows-of-open-tasks-are-done.md` (#1590),
`docs/tasks/1619-five-more-rows-of-open-tasks-are-done.md` (#1619) and
`docs/tasks/1643-four-more-rows-of-open-tasks-are-done.md` (#1643, whose
strikes Junco's revert `3cd387b4` carried out of `main` with the failed
lot); `docs/rules/files.md`, 28 December 2026 entry.

## Note

The strikes preserve each row byte-for-byte outside the strike itself, with
phase links only: `AGENTS.md` weighed 78,574 of its 84,000 bytes without the
waiting rows on 30 December 2026. Every constructed strike passes
`struck_only` against `main`'s checker before it is committed.
Struck in #1702 on that shape.
