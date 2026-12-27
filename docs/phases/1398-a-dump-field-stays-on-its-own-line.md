# Phase 1398: the document title and the layout fields stay on one line

Row `docs/tasks/terminal-viewport-clipping-and-ink.md` (row 65 of the table),
failing [finding 1398](../findings/1398-a-page-could-forge-a-dump-line.md).

## What was wrong

Phase 1370 gave comment and processing-instruction data `terminal_safe_line`
and left every other field of the human dumps on `terminal_safe`, which keeps
a tab and a newline as itself. Two of those fields are written straight from
page data:

* `--dump-dom`'s own first line, `#document (title: "…")`, took the document
  title from `Document::dump_open` through `terminal_safe`. A page with
  `<title>T&#9;X&#10;Y</title>` printed `#document (title: "T<TAB>X` and then a
  second line `Y")` — the page's newline became a line of the report, and its
  tab became a tab stop.
* `--dump-layout`'s box labels took the element id and the two text branches
  from `LayoutBox::dump` through `terminal_safe`. `<div id="i&#9;d">` printed
  `BlockBox #i<TAB>d`; a text run of `one&#10;two` printed `text="one` and a
  second line `two"`.

The DOM attribute line is #1393's piece and the CSS and paint lines are
#1396's; this phase takes the document title and the layout fields, which
#1396 measured and recorded without claiming.

## The fix

`terminal_safe_line` — Phase 1370's filter, which applies `terminal_safe` and
then writes a tab and a newline as the two characters `\t` and `\n` — is used
for the title (`src/dom/Document.cpp`) and for the id label and both text
branches (`src/layout/LayoutBox.cpp`). Nothing in the DOM or the layout tree
changes: the escape is a representation in the dump, and the page's own data
still reads back byte for byte.

## The measurements

| field | page | `main` | this |
| --- | --- | --- | --- |
| title | `<title>T&#9;X&#10;Y</title>` | `#document (title: "T<TAB>X` + a second line `Y")` | `#document (title: "T\tX\nY")` |
| layout id | `<div id="i&#9;d">` | `BlockBox #i<TAB>d` | `BlockBox #i\td` |
| layout text | `<p>one&#10;two</p>` | `text="one` + a second line `two"` | `text="one\ntwo"` |

`main` is `16932b77f` (the merge-base of this branch), built in a worktree
with this phase's suite and without its change.

## What is held

* `tests/suites/1398-a-dump-field-stays-on-its-own-line.cpp` — red on `main`,
  green here: the title, both layout text branches and the id label each write
  `\t`/`\n` and no raw byte, and the page's own data is unchanged.
* `tests/suites/439-layout-terminal-safety.cpp` — Phase 439's layout suite
  asserted the old behaviour for a tab and a newline in a text run; its
  expectation is updated to the escape, and its attack on the control bytes a
  terminal acts on is unchanged.
* `tools/security/verify_page_text_terminal.py` — the real CLI, now 28/28
  (21/21 before): a title with a tab and a newline prints no control byte,
  writes `\t`/`\n`, and adds no line against a title of the same shape with no
  control character; a layout id with a tab prints no control byte and writes
  `\t`.

## What is left

The row's `Still open` clause is narrowed, not closed: the filter assumes a
UTF-8 terminal; the CSS and paint dump lines (#1396) and the DOM attribute
line (#1393) are other pull requests'; other direct terminal writes and
terminal input/prompt echo; cell-origin rather than pixel clipping; and shadow
blur.
