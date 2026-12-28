# Finding 1146 — a blockquote is not indented and a pre has no margin in layout

The layout user-agent sheet makes `blockquote` and `pre` blocks and gives them no
margin. Chromium 158 indents a quotation 40px on each side and gives both elements
16px above and below, and a quotation inside a quotation collapses its margins with
its parent's. The engine drew a quotation at the page's edge and a `pre` against the
text above it.

Phase 1146 adds the two rules of the standard to the layout sheet. The standard's
own sheet (`getComputedStyle`) already said these values, so a script was told a
margin that layout did not give.

Still open beside it, in row 873: the `p` margin (the open row is #1070), the sizes
of the headings, `dl` and `dd`, the markers, and `small`.
