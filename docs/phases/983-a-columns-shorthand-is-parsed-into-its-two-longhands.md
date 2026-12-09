# Phase 983 — a `columns` shorthand is parsed into its two longhands, and reads back width first

Phase 973 measured this row at **479 graded answers** and wrote it down as the
cheapest of its three causes. This closes it.

## The rule

`columns` is `column-width || column-count` (CSS Multi-column 1 §4). The `||`
combiner takes either part in either order, at most once each, and requires at
least one; the shorthand then **serialises width first**, whatever order it was
written in. Both references agree on all of that, and on three things a token-level
implementation gets wrong:

| written | both references | this engine, before |
| :--- | :--- | :--- |
| `columns: 2 100px` | `100px 2`, `column-count` `2`, `column-width` `100px` | `2 100px`, both longhands `''` |
| `columns: 100px 2` | `100px 2` | `100px 2` (text right), longhands `''` |
| `columns: 2` | `2`, `column-width` `auto` | `2`, longhands `''` |
| `columns: auto 100px` | `100px` | `auto 100px` |
| `columns: 2 3` | dropped — two counts is not a `columns` | kept, `2 3` |
| `columns: 0` | `0px` — a bare zero is a *length*, not a count | kept as `0` |
| `columns: -1px`, `columns: 1.5` | dropped | kept |
| unset, computed | `auto` | `auto auto` |

## What the work is

Four small things in `src/js/DomStyleBindings.cpp`, each of which a browser has to
do and a text-copying implementation cannot:

1. **A grammar for `column-count`** — `ValueKind::Integer` with `auto`, so `1.5` is
   refused and `2` is a count.
2. **An expansion** — `columns` joins the inline shorthand table as
   `{column-count, column-width}`, and its expander takes each part in either order,
   refuses a second count, and lets a bare `0` fall to the *width* because a length
   takes it first.
3. **A serialisation** — width first, with whichever part is `auto` left out, and
   `auto` alone when both are.
4. **The distinction between a shorthand that was written and two longhands that
   were not.** Both references answer `''` for `columns` when the reader set
   `column-width` and `column-count` one at a time, and leave the two longhands
   listed in `cssText`; a naive expansion assembles `10px 3` out of them, and that
   was the one regression this work caused on its first attempt — caught by the
   differential's own ledger, `columns-longhands-first`, in 200 cases. The fix is a
   marker under the shorthand's name, written when the shorthand is, implicit so it
   is never listed itself, and asked by the serialiser instead of the longhands.

The initial value also had to change: `columns` computes to `auto`, not
`auto auto`, because the shorthand serialises with the part that is `auto` left out.

## Where it is checked

- `tests/suites/983-a-columns-shorthand-is-parsed-into-its-two-longhands.cpp` — the
  shorthand in both orders, the longhands it sets, the refusals (`2 3`, `-1px`,
  `1.5`), the bare `0` that is a length, two longhands that do not make a shorthand,
  the computed `auto`, a rule's `cssText`, the `style` attribute, and `!important`
  travelling with both longhands.
- `make diff-values` — **1,081 disagreements fall to 602**, and the 479 that go are
  exactly the row's count: the seven `columns` questions and the mutation control
  they feed.

## What is left

The two other causes Phase 973 opened are untouched and still counted:
the elliptical `border-radius` (402 answers) and the unclosed `calc(` (200). The
ledger `tests/computed/values-ledger.txt` holds 602 lines and may only fall.
