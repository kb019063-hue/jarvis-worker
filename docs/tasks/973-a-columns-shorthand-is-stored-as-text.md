# A `columns` shorthand is stored as text, and its longhands stay empty

**Done in Phase 983** ([phase](../phases/983-a-columns-shorthand-is-parsed-into-its-two-longhands.md)):
the shorthand is parsed into `column-count` and `column-width`, refused when it holds
two counts, serialised width first, and assembled from its longhands only when it was
written. `make diff-values` fell by exactly this row's 479.

`columns` is `column-width || column-count` in the grammar. Written
`columns: 2 100px`, both references store `100px 2` — the grammar's order, not the
text's — and set `column-count: 2` and `column-width: 100px` from it. This engine
keeps the shorthand's text as given and expands nothing:

| written | jsdom 31.0.0 and Chromium 158.0.0 | this engine |
| :--- | :--- | :--- |
| `columns: 2 100px` | `100px 2`; `column-count` `2`; `column-width` `100px` | `2 100px`; `''`; `''` |
| `columns: 100px 2` | `100px 2`; `2`; `100px` | `100px 2`; `''`; `''` |
| `columns: 2` | `2`; `column-count` `2` | `2`; `''` |
| `columns: auto 100px` | `100px`; `column-width` `100px` | `auto 100px`; `''` |
| `columns: 2 3` | dropped — two counts is not a `columns` | kept, `2 3` |
| `x { columns: 2 100px }` inserted as a rule | `x { columns: 100px 2; }` | `x { columns: 2 100px; }` |

Measured by Phase 973 at **479 graded answers**: `make diff-values`,
`tests/computed/values-ledger.txt`, questions `columns-two-then-width`,
`columns-width-then-two`, `columns-count-only`, `columns-auto-width`,
`columns-two-counts`, `columns-in-a-rule`.

**Why it matters.** A column layout is set with the shorthand and *read* with the
longhands — `getComputedStyle(el).columnWidth` is how a page asks how wide a column
is. Here the shorthand answers and the longhands do not, so a script that sets
`columns` and reads back `column-width` gets nothing, and a validator that should
drop `columns: 2 3` keeps it.

**The fix** is the one every other shorthand here already does: parse `columns` into
its two components (an integer to `column-count`, a length or `auto` to
`column-width`), refuse a value with two counts, serialize as
`column-width column-count` with an absent component omitted, and wire the shorthand
to set and read the two longhands. The corpus is the test: `make diff-values` must
report 479 fewer disagreements and the ledger must fall by the same number.
