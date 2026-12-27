# Finding 1398: a page could forge a line of the dumps

The human dumps write page data after `terminal_safe`, which refuses the bytes
a terminal acts on but keeps a tab and a newline as itself. A page's own tab or
newline in a field the dump prints therefore became a tab stop or a line of the
report: the document title (the first line of `--dump-dom`), and the id label
and text of a layout box (`--dump-layout`). Phase 1398 applies Phase 1370's
`terminal_safe_line` to those fields, so both are written as the two characters
`\t`/`\n`; the DOM and the layout tree are unchanged. The DOM attribute line is
#1393's and the CSS and paint lines are #1396's.
