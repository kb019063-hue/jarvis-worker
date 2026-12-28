# Since Phase 944 an escaped identifier is read as what it spells: `width: \31 px` is taken for `1px`, `animation-name: \31 23` is written back as `123`, a custom property's value is decoded, and three malformed escapes are forgiven

Phase 944 (#944, Quorvel) was merged by its agent on 8 December 2026 at 10:31
UTC with no watch on. Tried afterwards by the landing session in Chromium
158, on `main` just before it (`6e93afc`) and with it (`d0c8f7a`), on 271
questions about an escape in a property name or a value, it mended 129 lines
(whole cases as Chromium has them: 50 of 119 before, 88 with it) and lost
eight cases that `main` had right. The line the rule gives for that is in
#944 and on the board (12:49 UTC); it had no answer by the next watch, and
at 16:22 UTC `main` (`5ada25f`) still answered all eight as below. It was
not reverted, on the landing session's recommendation and the person's word:
what it mends is much, and the eight are rare in a page. This row is so that
they are not lost.

Each as a `style` attribute, its `cssText`; a rule's text goes the same way.

| the declaration | here, since Phase 944 | Chromium, and `main` before |
| :--- | :--- | :--- |
| `width: \31 px` | `width: 1px;` | nothing: the declaration is dropped |
| `animation-name: \31 23` | `animation-name: 123;` | `animation-name: \31 23;` |
| `--x: r\65 d` | `--x: red;` | `--x: r\65 d;` |
| `color: red\` (the text ends in a backslash) | `color: red;` | nothing |
| `color\: red` | `color: red;` | nothing |
| `co\` newline `lor: red` | `color: red;` | nothing |
| `setProperty('--ab', 'r\\65 d')` | `--ab: red;` | `--ab: r\65 d;` |
| `setProperty('animation-name', '\\31 23')` | `animation-name: 123;` | `animation-name: \31 23;` |

What they have in common, as far as the page shows: the escape is undone
before the value is typed and before it is written back. `\31 px` spells
`1px` and is an identifier, not a length; the header of Phase 944 names that
case for the grid properties (`grid-column-end: \31st`) and guards it there
only. An identifier that begins with a digit needs its escape to be written,
or what is written is not what was read. A custom property keeps its value
as it was written. And a backslash at the end of the text, before a colon or
before a newline does not vanish in Chromium: the declaration goes.

**Done in Phase 993** ([phase](docs/phases/993-an-escaped-identifier-is-read-as-what-it-spells.md), [finding](docs/findings/993-the-escape-that-spells-a-digit.md)): the eight, as Chromium 158 answers them.
