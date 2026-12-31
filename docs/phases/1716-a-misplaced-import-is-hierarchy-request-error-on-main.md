# A misplaced `@import` already throws `HierarchyRequestError`

**Phase 1716** is a documentation change. Task 853 and its row in `AGENTS.md` said that a misplaced
`@import` throws `SyntaxError` and that nothing was fixed. Phase 928 had already made it throw
`HierarchyRequestError`, which CSSOM §6.4.2 requires and which both references throw.

Checked on `main` at `ffb8c8f1` with `build/litebird --dump-dom` on a page that calls
`insertRule('@import "x.css";', sheet.cssRules.length)` on a `<style>` with one rule. The title read
`HierarchyRequestError`, and `insertRule` at index 0 was accepted, as it should be. No engine code
changed.

The row and the task file now say so: the row is struck through with `Done in Phase 928`, and the task
file names this phase as the check.
