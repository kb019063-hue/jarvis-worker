# The `@import` row was stale after Phase 928

**Finding 1716.** A row of the open tasks, and the task file behind it, still said that a misplaced
`@import` throws `SyntaxError`. Phase 928 changed that to `HierarchyRequestError`, so the row was
reporting a defect that no longer exists.

The check: on `main` at `ffb8c8f1`, `insertRule` of an `@import` after a rule throws
`HierarchyRequestError` (the spec's answer and both references'), and at index 0 it is accepted.

Nothing else in the task was re-measured here: the 200 rule-list answers that Phase 928 measured are
its own record (`docs/phases/928-misplaced-css-import-errors.md`), and this finding does not re-grade them.
