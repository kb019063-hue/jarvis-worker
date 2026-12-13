# Phase 1075 — `insertRule` with no index inserts at 0

Row "What is left beside Phase 928: a sheet's rule list has no `@import`,
`@namespace` or `@layer` statement, `insertRule` refuses the ones a browser
takes, and with no index it appends" (task 947) lists four things. This phase
takes one of them, the position of a rule inserted with no index. The other three
stay open in the row.

## What was wrong

`CSSStyleSheet.insertRule(text)` with no index appended the rule after the last
one. CSSOM gives the index an optional argument with a default of 0, so the rule
goes first. Chromium 158 and jsdom 31 both put it first:

| sheet | call | Chromium 158 and jsdom 31 | engine before |
|---|---|---|---|
| `p{color:red}` | `insertRule('q{color:blue}')` | returns 0; `q` is first | returns 1; `p` is first |
| empty | `insertRule('q{color:blue}')` | returns 0 | returns 0 |
| `p{color:red}` | `insertRule('q{}')`, then `insertRule('r{}')` | `r`, `q`, `p` | `p`, `q`, `r` |
| `p{color:red}` | `insertRule('q{}', 1)` | returns 1; `q` at 1 | returns 1; `q` at 1 |

## Change

`insertRule` (`src/js/DomStyleBindings.cpp`) starts `index` at 0 instead of the
number of rules. An explicit index is read as before, and the `IndexSizeError`
for an index past the end is unchanged.

**A bridge for `@import`.** An `@import` text with no index (or `undefined`)
keeps the end of the sheet, as before this phase. The engine does not store
`@import` or `@layer` statements (task 947), so at index 0 it cannot tell that
the browser refuses an `@import` in front of an `@layer` statement. The Lander's
page (`ins`, 9,167 lines on `main` `c215a2e`) found two lines lost to the new
default for exactly that: a sheet of `@layer a; @import …; #T { }` with the
`@import` and no index, which the browser refuses with `HierarchyRequestError`.
With the bridge those two lines are main's again, and the other lines of the
page keep the change: 118 mended, 0 lost.

**A known gap, unchanged from `main`.** On a sheet of one style rule, the browser
takes an `@import` at index 0 (returns 0); this engine refuses it with
`HierarchyRequestError` with no index, as `main` did, and with `SyntaxError` at
index 0 as before. Storing the statements is the rest of task 947.

## Measurement

The table above, against the engine built from this branch, Chromium 158 and
jsdom 31, with the same page: all four rows agree with both references.

## Suite

`tests/suites/1075-insert-rule-without-an-index-goes-first.cpp`: no index on a
sheet of one rule, two no-index inserts in a row, an explicit index, an index past
the end, a no-index insert into a group rule, an `@import` with no index and with
`undefined` after a style rule (`HierarchyRequestError`, as before), and an empty
constructed sheet.
