# Phase 785 — three open rows whose work was already done

Finding 785. No engine code changes: this phase only corrects what the table and
one task file say, and it runs the suites that show the work is done.

## What was checked

Three items were still listed as open. Each was checked against its phase's
suite on the engine code of `dc7f331` (the commit this branch starts from):

| Row | Still listed as | Evidence | Result |
|---|---|---|---|
| `FormData` bodies reach the wire as `multipart/form-data` since Phase 488 | "HTML form *navigation* multipart bodies" open, in its task file | `tests/suites/673-form-submission-navigation.cpp` (POST multipart, file part, boundary, `Content-Type`): exit 0 | Done in Phase 673. Streaming `ReadableStream` bodies stay open. |
| A whitespace-only text node between two inline elements is dropped (Phase 698) | the row, unstruck | `tests/suites/698-a-space-between-inline-siblings-is-kept.cpp`: exit 0; `<p><b>Hello</b> <i>world</i></p>` lays out a 95px line with the space | Done in Phase 698. Row struck through. |
| Four `Object.prototype` methods refused `null`/`undefined` receivers (Phase 445) | the row, unstruck | `tests/suites/445-object-prototype-methods-refuse-null-and-undefined.cpp`: exit 0 | Done in Phase 445. Row struck through. |

The two suites were run one at a time with `make suite SUITE=<name>`. The
Phase 673 suite was run too, and passed.

## What changed

- `AGENTS.md`: the rows for Phase 698 and Phase 445 are struck through, with
  "Done in Phase N" and their phase and finding links, and the task link kept.
  Each row also names this phase, which the claim check requires of a row it
  changes. Two lines changed in total.
- `docs/tasks/formdata-bodies-reach-the-wire-as-multipart-form-data-since.md`:
  its open item is narrowed. Navigation multipart is covered by Phase 673; the
  streaming `ReadableStream` bodies remain. The row itself stays open.
- Row counts: 85 open rows of 88 (`python3 tools/tasks.py`), down from 87 of 87
  before the three rows were checked.

## Where the staleness came from

See finding 785. In short: Phase 445 merged on 25 November and Phase 698 on 3
December, and neither struck its own row. Phase 673 struck its row on 3 December
and left the FormData task file's open-item list unchanged.

## Not checked here

About 25 other rows describe a fix with "since Phase N" and no "Still open" line.
They may be finished in the same way. They were not run in this phase, and no
row was changed for them.

## Verification

- `python3 tools/ci/check_docs.py`: 0 failures.
- `python3 tools/tasks.py`: 85 open task(s) of 88 rows.
- The three suites above: exit 0, each run alone.
- No engine file changed, so `make test`, `make wpt`, `make render-conformance`
  and `make reference-diff` are unchanged by this phase.
