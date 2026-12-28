# The condition reader was the only door

Finding 1528, of [phase 1528](1528-css-supports-reads-a-bare-declaration.md).

`CSS.supports` was read as two doors for a long time: a condition reader for
one argument and a declaration reader for two. Phase 922 built the condition
reader against `@supports` itself, so that a rule a page features and a rule
the engine applies are the same rule — and it wired the one-argument form to
that reader alone. The declaration reader was already there, thorough, with
escapes, comments and `var()` all decided; nothing called it with a bare
declaration.

The measurement that made this visible is the smallest possible one: the same
question in three spellings.

| spelling | before | after | Chromium 158 |
| --- | --- | --- | --- |
| `CSS.supports('color: red')` | `false` | `true` | `true` |
| `CSS.supports('(color: red)')` | `true` | `true` | `true` |
| `CSS.supports('color', 'red')` | `true` | `true` | `true` |

Two of the three agreed before the phase, which is why it was easy to believe
the form worked: any test written with parentheses passed. What a page does,
though, is write the declaration — `CSS.supports('display', 'grid')` in old
code, `CSS.supports('display: grid')` in new — and the new spelling was the
one that lied.

The fix is one line of routing (CSS Conditional 3 §3: parse the argument as a
`<supports-condition>`, and as a `<declaration>` when it is not one) and the
suite is the table of what the declaration reader already knew: 69 rows, of
which 40 are conditions and bare declarations that never change, and 29 are the
new answers. Nothing the condition reader answers moved, which the suite pins
row by row.

What a later phase should know: the two doors still share one declaration
reader, so a shape the declaration reader refuses — a property the engine does
not carry (`text-decoration-skip-ink` today) — is refused in three spellings
rather than one. That is honest, and it makes the next property's absence
visible in three places at once.
