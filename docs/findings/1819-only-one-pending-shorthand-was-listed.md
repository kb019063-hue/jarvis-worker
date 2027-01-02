# Finding 1819 — only one pending shorthand was listed by its longhands

**Severity:** a CSSStyleDeclaration's `length` and `item()` disagree with both
references for a declaration whose `var()` has not been substituted; the
stored value, `cssText`, the declared read and the computed value are all
already right. It is the last open item of
[task 1256](../tasks/1256-duplicate-declarations-keep-their-first-index.md):
"A pending `margin: var(--x)` is still listed as `margin` here rather than its
four covered longhands, including when duplicated; that is a representation
gap, not repaired by ordering concrete entries."

Measured on `main` `6fe8e8b6` with one page over all 35 shorthands of
`inline_shorthands()`, each written as `name: var(--v);` through `cssText`,
asked of jsdom 31.0.0, Chromium 158.0.0 and `build/litebird --run-script`:
28 enumerations where the two references agree and this engine differs, seven
splits, 0 unanswered. An example of each kind:

| shape | both references | here |
| :--- | :--- | :--- |
| `margin: var(--v);` | `4`, `margin-top,margin-right,margin-bottom,margin-left` | `1`, `margin` |
| `font-variant: var(--v);` | `7`, `...ligatures,caps,alternates,numeric,east-asian,position,emoji` | `1`, `font-variant` |
| `background: var(--v);` | split (Chromium 10 names, jsdom 12) | `background` |

## Cause

CSS Variables 1 §3.1 keeps a value carrying `var()` as written until
substitution, so `Block::set` stores one entry under the shorthand's name and
no longhands; that part is right, and `Block::get` reads it back as written
while `cssText` serialises the shorthand. `Block::listed_count` and
`listed_name` then simply return that one entry. Phase 1278 ordered surviving
concrete entries and Phase 1445 partitioned important ones, but neither had a
rule for a pending shorthand. The one exception was `pending_transition`: a
five-name list hard-coded inside both methods, added for `transition` alone,
which Chromium answers and jsdom does not (so it is a split, not a graded
claim).

CSSOM §6.6.1 lists the longhands a shorthand covers; the browser answers
`length 5` for `transition: var(--x)` and the five longhand names from
`item(0)`, each longhand itself `''`, while `cssText` writes the shorthand.
The same rule holds for 28 of the 35 inline shorthands. Two of them put the
same longhands in a different order from the table `serialize_inline` reads:
`font-variant` (alternates before numeric) and `text-decoration` (thickness
before style and colour); the enumeration order is measured, not borrowed.

## What the measurement showed

A 204-read trial asked `length`, every `item()` name, `cssText`, the declared
read and the priority of all 28 shorthands, plus duplicated pending
shorthands at the cssText and attribute doors, a longhand before one, an
`!important` one, `setProperty`, a closed shorthand, a plain `var()` longhand,
a sheet rule's style and two split-shorthand controls. 199 reads had the two
references in agreement; `main` differed on 70 of them, this phase on three,
all three the same pre-existing `longhand-after` shape (a longhand written
*after* a pending shorthand), recorded as
[its own row](../tasks/1819-a-longhand-written-after-a-pending-shorthand.md).
`tests/suites/1819-a-pending-shorthand-lists-its-covered-longhands.cpp` pins
the other 196 answers; on `main` it prints 67 differing lines instead of
`ok 196`. The five splits (`important-items`, `important-text`,
`split-transition-items`, `split-background-len`, `split-background-items`)
are unchanged from `main`, as are `cssText` and every declared read.

## The narrow rule, and what it keeps out

`pending_shorthand_longhands` in `src/js/DomStyleBindings.cpp` returns the
longhands `length` and `item()` should name for an entry whose value holds a
`var()`: the existing five `transition` names, the two measured orders, or the
`inline_shorthands()` table's order. `listed_count`/`listed_name` skip any
longhand the block already holds, exactly as the old `pending_transition` code
did. The seven split shorthands (`border`, `columns`, `font`, `outline`,
`transition`, `background`, `mask`) return `nullptr`: no answer is graded
where the references disagree, and `transition` keeps Chromium's old answer by
the first branch. No writer of the store, serializer, declared read or
substitution changed; the value's text is still the one the page wrote.

## What is still open

Only the new `longhand-after` row: a later longhand of a pending shorthand
leaves an empty declaration block here where both references list and
serialise four. The seven splits are recorded, not claimed, and the
`shorthands()` table's grid-only shorthands were not part of this
measurement.
