# Finding 983 — what a `columns` shorthand costs

Status: **closed**. Phase 983
(`docs/phases/983-a-columns-shorthand-is-parsed-into-its-two-longhands.md`) closed
cause 1 of finding 973, and the differential that measured it says so in a number.

## The measurement

```
before   200 cases, 4626 graded answers, 0 excluded, 1081 disagreements
after    200 cases, 4626 graded answers, 0 excluded,  602 disagreements
```

The 479 that went are exactly the row's count: seven `columns` questions
(`columns-two-then-width`, `columns-width-then-two`, `columns-count-only`,
`columns-auto-width`, `columns-two-counts`, `columns-longhands-first`,
`columns-in-a-rule`) and the mutation control they feed. The ledger
`tests/computed/values-ledger.txt` went from 1,081 lines to 602 and a plain
`make diff-values` is exact against it.

## What the fix is, in four sentences

`column-count` gets a grammar of its own (`ValueKind::Integer` plus `auto`, so `1.5`
is refused and `2` is a count); `columns` joins the inline shorthand table and its
expander takes `column-width || column-count` in either order, refusing a second
count and letting a bare `0` fall to the width because a length takes it first; the
serialiser writes the width first and leaves out whichever part is `auto`, with
`auto` alone when both are; and the shorthand is assembled from its longhands only
when it was written — a marker under the shorthand's name, implicit so it is never
listed, which the serialiser asks instead of the longhands.

## The regression this nearly shipped

The first attempt assembled `columns: 10px 3` out of two longhands the reader had
set one at a time, where both references answer `''` and leave the longhands listed
in `cssText`. The differential caught it as a `REGRESSION` on its own ledger line,
`columns-longhands-first`, in 200 cases, before the pull request was pushed — which
is the argument for keeping a lane's ledger beside the code it grades: the point of
the line is not to describe the defect but to notice when a fix creates one.

## What it leaves

Two causes of finding 973 are untouched: the elliptical `border-radius` (402
answers) and the unclosed `calc(` (200). The ledger holds 602 lines and may only
fall.
