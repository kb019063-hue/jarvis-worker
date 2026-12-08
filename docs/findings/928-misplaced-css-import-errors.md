# Finding 928 — a misplaced import was mistaken for invalid syntax

For an import after a style rule, Chromium 158 and jsdom 31 both report
`HierarchyRequestError`; the engine reported `SyntaxError`. Phase 928
recognizes a conservative set of import URL and media tokens and distinguishes
wrong placement from an invalid rule, without silently accepting an import it
cannot load. On starting main this heals the last 200 rule-list differential
answers, with no new disagreements.

Valid imports at a legal position and full import grammar are still not
implemented. [Phase 928](../phases/928-misplaced-css-import-errors.md) records
reference measurements, error precedence, verification, and the boundaries.
