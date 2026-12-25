# Finding 1423 — three text properties took any value, and answered no to all of them

## What was found

Reading the text properties the engine keeps without a grammar turned up three
in one family, all `text-decoration`'s or the text's own overflow:

| write | Chromium 158 | the engine before |
| :--- | :--- | :--- |
| `text-decoration-style: red` | refused, `solid` | kept, `red` |
| `text-decoration-style: solid dashed` | refused | kept, `solid dashed` |
| `text-underline-position: 0` | refused, `auto` | kept, `0` |
| `text-underline-position: left under` | kept, serialized `under left` | kept as `left under` |
| `text-underline-position: left right` | refused | kept |
| `text-overflow: clip ellipsis` | refused, `clip` | kept |
| `text-overflow: "..."` | kept | kept (the one that agreed) |

and, the other way round, `CSS.supports` said **false** to every one of their
values, the valid ones included: `CSS.supports('text-decoration-style', 'wavy')`
was false where the browser answers true.

## Why

`property_rules()` is the table that decides what a declaration may hold, and a
property it does not name falls through to `canonicalize_css_value`, which keeps
whatever it is given. None of the three was in it. `@supports` asks the CSS
parser's own fallback list, which knows a property by name and asks the keyword
table for its value — and a property of the table with no keywords is answered
false, so the two defects were one absence seen from two sides.

## What it cost

Two grammars of their own, one keyword row, one name list. The subtlety is
`text-underline-position`: `[ under || left || right ]` is order-insensitive but
allows `under` beside exactly one of the other two, so `left right` and
`under left right` are not values, and both references serialize what they keep
as `under left` / `under right`. `text-overflow`'s string form keeps its case
and its quotes, so its normalizer reads the value as written rather than the
lowercased copy the other grammars use.

## What it did not fix

`CSS.supports('color: red')` — the one-argument form with a bare declaration —
is false here for every property, including ones the engine draws with. That is
a condition-reader defect of its own, written down as still open in the phase.
