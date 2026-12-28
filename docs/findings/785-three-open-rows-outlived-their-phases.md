# Finding 785 — three open rows outlived the phases that finished their work

**Severity:** documentation. No behaviour was wrong: the engine did what the
phases said. The table and one task file said otherwise, so the work looked open
to anyone who read them. Two rows had no "Still open" line and no strike-through.

**Found by:** a survey of the open rows of the task table, to choose the next
task. Three rows described work that the suites in the tree show as finished.

## Where it came from

- **Phase 445** (PR #445, merged 2026-11-25, `549c4343`): the row for the four
  `Object.prototype` methods was in the table unchanged when it merged, and it was
  still unstruck after it.
- **Phase 698** (PR #698, merged 2026-12-03, `3f542456`): its row for the
  whitespace-only text node was in the table unchanged when it merged, and it was
  still unstruck after it.
- **Phase 673** (commits `d0e2a14c` and `f0d767dc`, 2026-12-03): it struck its own row,
  "form submission", and did not touch the task file of the `FormData` row, which
  kept "HTML form *navigation* multipart bodies" in its open-item list. That work
  is covered by Phase 673's own suite.

In each case the phase that finished the work did not update the row or file
that still named it as open. Nothing later caught it, because a row is only
ever read by whoever is choosing a task.

## Why it survived

- **The suites were green.** Each of these fixes is covered by a suite that passes,
  so nothing failed when the table went stale.
- **A row is read only when a task is chosen.** Nothing compares the table with
  the suites, so a stale row costs nothing until someone picks it, and then it
  costs a survey.
- **The row text is accurate about the past.** "Since Phase N" reads as a
  statement of history, and so it did not look like an open item.

## Lesson

When a phase finishes a row's work, the same change should strike the row and
narrow the task file, the way Phase 673 did for its own row. A row that stays
unstruck after its phase lands is an open item, whatever its text says.
