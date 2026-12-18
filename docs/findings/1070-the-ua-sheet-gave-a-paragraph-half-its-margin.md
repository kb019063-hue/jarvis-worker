# Finding 1070: the UA sheet gave a paragraph half its margin

`p { margin: 8px 0 }` against the HTML standard's `1em`, which is `16px` at the
default text size. Half a margin — and because it collapses up through `body`
and `html` the error is not local: every box on a page that begins with a
paragraph sat 8px too high.

It surfaced while measuring the follow-ups of
`docs/tasks/759-absolutely-positioned-boxes-ignore-their-static-position.md`,
which named it. The row was right about the cause and stale about the number: it
says "the repro below is still 15px out", and the engine was 8px out, because
the page had changed since the row was written. Both readings are of the same
defect.

The headings were measured at the same time on the theory that a hand-written UA
scale would be wrong the same way. It is not: `h1`–`h4` match Chromium 158 to the
hundredth, and `dialog p { margin: 16px 0 }` does too. One rule in that sheet was
wrong, not its approach.

`1em` was used rather than `16px` because a UA sheet's length is the element's
own em: a paragraph inside a `font-size:10px` block gets `10px`, which is what
Chromium answers and what the suite pins.
