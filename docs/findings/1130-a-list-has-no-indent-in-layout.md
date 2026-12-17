# Finding 1130 — a list has no indent and no margin in layout

The layout user-agent sheet makes `ul`, `ol` and `li` blocks and gives them nothing
else. Chromium 158 indents a list's items by 40px and gives a list 16px above and
below it; a list inside a list has no vertical margin. The engine drew the items at
the page's edge with no space around the list, so a list read as bare lines.

Phase 1130 adds the list rules of the HTML standard to the layout sheet. The
standard's own sheet (`getComputedStyle`, `kElementDefaults`) already said these
values, so a script was told an indent that layout did not draw.

Still open beside it, in row 873: `dl` and `dd` are inline in layout (step 1), the
list markers are not painted, and a `p`'s margin is 8px where the standard has 16px
(the open row for that is #1070).
