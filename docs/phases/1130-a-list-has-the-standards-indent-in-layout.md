# Phase 1130 — a list has the standard's indent in layout

Row "Layout has a user-agent sheet of its own" (task 873, row 27) lists, in step
2, the margins and the padding of the standard. This phase takes the lists: `ul`
and `ol`. The row stays open for `dl`, `dd` and the other elements of the table,
for the markers, and for the blocks of step 1.

## What was wrong

The layout user-agent sheet (`default_user_agent_stylesheet`, `src/css/StyleResolver.cpp`)
made `ul`, `ol` and `li` blocks, and gave them no margin and no padding. So a list
was drawn at the page's edge: `<ul><li>one</li><li>two</li></ul>` put both items at
`x = 8` (the body's margin), where Chromium 158 puts them at `x = 48`, and the list
had no space above or below it. A nested list had none either.

## Change

Two rules in the layout sheet, after the `p` rule:

- `ul, ol { margin: 16px 0; padding-left: 40px; }` — a list has a block's margins and
  its indent as padding.
- `ul ul, ul ol, ol ul, ol ol { margin-top: 0; margin-bottom: 0; }` — a list inside a
  list has no vertical margin.

`getComputedStyle` is unchanged: this is the layout sheet, and the standard's sheet
(`kElementDefaults`) already had these values.

## Measurement

`body { margin: 0; font: 16px/20px monospace }`, Chromium 158 and the engine after the
change (top, left in CSS px):

| element | Chromium 158 | engine before | engine now |
|---|---|---|---|
| `ul` (height 60) | 16, 0 | 8, 0 | 16, 0 |
| first `li` | 16, 40 | 8, 8 | 16, 40 |
| nested `ul` | 36, 40 | not measured | 36, 40 |
| nested `li` | 36, 80 | not measured | 36, 80 |
| `ol` | 92, 0 | not measured | 92, 0 |

With the default text metrics of the engine, a line is 1px taller than Chromium's,
and a `p` has an 8px margin where the standard has 16px (the open row for that is
#1070). Those are the remaining differences; the indent and the list's own margins
agree.

## Suite

`tests/suites/1130-a-list-has-the-standards-indent-in-layout.cpp`: the page above,
read by `getBoundingClientRect`.
