# Phase 803 — eight open rows whose work was already done

Finding 803. No engine code changes. This phase corrects eight rows of the task
table, and records the suites that show their work is done. It is the second
pass of the stale-row survey that Phases 785 and 794 began.

## What was checked

Each row's title names a phase, and each was checked against that phase's
suite, on the engine of `0c2e98b` (the commit this branch starts from). The full
`make -j2 test` run on that commit is 803 PASSED, 0 FAILED.

| Row | Done in | Closed by | Suite that passes |
|---|---|---|---|
| Big5's single bytes are errors (since 245) | 245 | 697 | `245-big5-single-bytes`, `0x80_is_an_error_in_big5_…` |
| The 2D context has `reset`, `isPointInStroke`, `createPattern`, `createConicGradient` (since 280) | 280 | — | `280-canvas-2d-reset-and-patterns` |
| A `CanvasPattern` is a paint (since 370) | 370 | — | `370-a-pattern-is-a-paint` |
| Missing Latin composites use covered canonical parts (240) | 240 | — (later phases extend it: 250, 501, 534) | `240-latin-covered-decomposition` |
| The wrapper prototypes carry their internal slots (since 638) | 638 | — | `638-wrapper-prototypes-carry-their-internal-slots` |
| A class field on a frozen or closed object throws (since 651) | 651 | — | `651-class-fields-on-closed-objects` |
| `Object.prototype.toString` asks `Symbol.toStringTag` first (since 668) | 668 | — | `668-tostringtag-is-asked-first` |
| A typed array's brand is its internal slot (since 675) | 675 | — | `675-a-typed-array-brand-comes-from-its-slot` |

Each suite was found by its phase number, and each test in it was matched
against the `PASSED` lines of the full run.

## What changed

- `AGENTS.md`: eight rows struck through. Each says where its work was done and
  names this phase, which the claim check requires of a row it changes. The task
  links are kept. Eight lines changed.

## Not changed here

- **The Date rows** (phases 493 to 615, rows 23 to 38). Their task files say
  parsing and method gaps remain open, for example "Other ISO and legacy parsing
  remain open" in the end-of-day file. The table has no open row that names
  those gaps, so they are open work the table does not show. Striking the Date
  rows would hide them, and adding a row needs a check of the gaps first. They
  are left for a separate phase.
- **Row 14** (array destructuring, since 137) has no suite under its phase number.
- **Row 6** (the reference-engine diff) is still open: named lines and implicit
  columns remain.
- About 15 other rows were not read in this pass.

## Verification

- `make -j2 all` and `make -j2 test` on `0c2e98b`: 803 PASSED, 0 FAILED.
- The eight suites above: each passes in that run.
- `python3 tools/ci/check_docs.py`: run before the push.
- No engine file changed.
