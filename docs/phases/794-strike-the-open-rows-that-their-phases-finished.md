# Phase 794 — four open rows whose work was already done

Finding 794. No engine code changes: this phase only corrects four rows of the
task table, and it records the suites that show their work is done.

## What was checked

Each row's title named a phase, and the phases that closed the rest of the row
are named in the row. Each was checked against the suites of those phases,
on the engine of `b6db65f` (the commit this branch starts from). Every suite
named below passed in `make -j2 test` on that commit (796 PASSED, 0 FAILED).

| Row | Done in | Closed by | Suites that pass |
|---|---|---|---|
| The global object's `[[Delete]]` agrees with its own `[[GetOwnProperty]]` (since 431) | 431 | 690, 706 | `431-global-configurable` (its sloppy implicit global case), `436-implicit-global`, `706-a-bare-delete-asks-the-same-table-as-the-property-form` |
| `roundRect` rejects invalid radius lists before changing a path (since 466) | 466 | 475 | `466-roundrect-invalid-radii`, `475-roundrect-negative-dimensions-flip-corners` |
| An inline-block sits on the line (since 274) | 274 | 503 | `274-an-inline-block-sits-on-the-line`, `503-inline-block-baseline-padding` |
| An array's non-writable `length` was written through (since 428) | 428 | 680 | `428-an-array-length-is-not-writable`, `680-array-length-shrink-deletes-sparse-indices` |

Phase 690 has no suite under its own number. Its clause, a sloppy implicit global
reporting `configurable: false`, is tested by Phase 431's suite and Phase 436's
suite, which both pass.

## What changed

- `AGENTS.md`: the four rows are struck through, each says where its work was done
  and which phases closed its remaining clauses, and each names this phase. The
  task links are kept. Four lines changed.

## Not changed here

- The Date rows (phases 493 to 615 and the Phase 245 row for Big5 nearby) were not
  struck. Their task files say parsing and method gaps remain open, so striking
  them would hide work that is still open.
- Row 137 (array destructuring) has no suite under its number, so it was not struck.
- About 20 other "since Phase N" rows still need their own reading. None was changed.

## Verification

- `make -j2 test` on `b6db65f`: 796 PASSED, 0 FAILED.
- The suites in the table above: each passes in that run.
- `python3 tools/ci/check_docs.py`: run before the push.
- No engine file changed.
