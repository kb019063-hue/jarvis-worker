# An escaped identifier is read as what it spells

**Phase 993, finding 993.** Task 957 (the row "Since Phase 944 an escaped
identifier is read as what it spells") lists eight declarations that Phase 944
answered wrong. Phase 944 decoded every escape in a declaration, which is right
for an identifier and wrong in four places the standard and Chromium 158 mark
differently. This phase takes those eight; the row's other open items are left.

| the declaration | before (main, Phase 944) | after | Chromium 158 |
| :--- | :--- | :--- | :--- |
| `width: \31 px` | `width: 1px` | dropped | dropped |
| `animation-name: \31 23` | `animation-name: 123` | `\31 23` | `\31 23` |
| `--x: r\65 d` | `--x: red` | `r\65 d` | `r\65 d` |
| `color: red\` | `color: red` | dropped | dropped |
| `color\: red` | `color: red` | dropped | dropped |
| `co\`+newline+`lor: red` | `color: red` | dropped | dropped |
| `setProperty('--ab', 'r\\65 d')` | `red` | `r\65 d` | `r\65 d` |
| `setProperty('animation-name', '\\31 23')` | `123` | `\31 23` | `\31 23` |

The same seven declarations written as stylesheet rules give the table's
answers too (checked by a probe page; Chromium itself was not run here).
`color: \72 ed` still reads `red`.

## The change

- `css_decode_escapes` (`include/litebird/css/CssText.hpp`): a backslash before
  a newline, or at the very end, is not an escape (CSS Syntax 3 §4.3.7). It
  stays as written, and the value or name it ends is invalid. An escape that
  spells a digit at the start of a token stays as written (`\31 px` is the
  identifier `1px`, not a length; `\31 23` is not the number 123).
- `css_find_colon`: a colon that a backslash escapes is part of the name, so
  `color\: red` has no colon and no declaration.
- A custom property's value keeps its source (CSS Variables 1 §2), both in a
  style attribute or `cssText` and in `setProperty`. Its name still decodes, so
  `--\78 ` is `--x` (Phase 944).
- The same decode runs in the stylesheet parser (`src/css/CssParser.cpp`) and in
  the `cssText` and `setProperty` paths (`src/js/DomStyleBindings.cpp`).

## What it measures

- Suite 993 (`tests/suites/993-an-escaped-identifier-is-read-as-what-it-spells.cpp`):
  the eight rows, plus `color: \72 ed` still reading `red`. It fails without the
  change and passes with it (mutation checked).
- `make test`: 932/932 suites, including Phase 944's and 968's.
- JS 1154/1158, DOM 678/678; render 77/78 and 41/41 as recorded; reftests
  ledger exact.
- test262 (built-ins, language, annexB): 38,721. `main`'s last recorded figure
  is 38,700 (Phase 968); this branch is based on a later `main`, and I did not
  run a paired base binary, so the +21 is not attributed to this change.

Not run: `diff-declarations`, which needs jsdom and Chromium, neither installed
in this sandbox. The Chromium column above is the one task 957 recorded, and
the probe here reproduced the "here" column before the change.

## What is not in it

`diff-declarations` could not run here (it needs jsdom and Chromium). The eight
cases are the whole of task 957's open list; the grid properties keep their
source, as they did before this phase.
