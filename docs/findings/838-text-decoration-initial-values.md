# Finding 838 — a computed color is not enough to serialize a shorthand

`text-decoration: underline currentcolor` and `text-decoration: underline red`
with `color:red` have the same resolved decoration-color longhand, but
Chromium 158 and jsdom 31 serialize their computed shorthands differently:
`underline` and `underline rgb(255, 0, 0)`. The currentcolor keyword remains
semantic across explicit inheritance, resolving on the child. Phase 806's
engine put the resolved color and initial `solid` into both shorthands.

Phase 838 follows the winning color declaration through inheritance, omits
the semantic initial parts and preserves noninitial parts, including
thickness. Seven computed ledger answers, three declaration API length answers and 16
declaration-list length answers now agree without new debt; see [phase 838](../phases/838-text-decoration-computed-serialization.md)
for commands, coverage, and limits.
