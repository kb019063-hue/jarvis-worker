# Phase 1146 — a blockquote and a pre have the standard's margins in layout

Row "Layout has a user-agent sheet of its own" (task 873, row 27) lists, in step
2, the margins of the standard. Phase 1130 took the lists. This phase takes
`blockquote` and `pre`. The row stays open for `dl`, `dd`, the other headings'
sizes, `small` and the rest of the table, and for the markers.

## What was wrong

The layout user-agent sheet (`default_user_agent_stylesheet`, `src/css/StyleResolver.cpp`)
makes `blockquote` and `pre` blocks and gives them no margin. So a quotation was
drawn at the page's left edge with no space above or below, and a `pre` touched
the text before it. The standard's own sheet (`getComputedStyle`) already gives
`blockquote` `16px 40px` and `pre` `16px 0`.

## Change

Two rules in the layout sheet, after the list rules:

- `blockquote { margin: 16px 40px; }`
- `pre { margin: 16px 0; }`

`getComputedStyle` is unchanged.

## Measurement

`body { margin: 0; font: 16px/20px monospace }`, with `div`s for the neighbours
(a `p` has its own margin, which is #1070's row). Chromium 158 and the engine after
the change agree exactly on every box:

| element | top, left, width | Chromium 158 | engine before | engine now |
|---|---|---|---|---|
| `blockquote` | 36, 40, 720 | yes | 20, 0, 800 | 36, 40, 720 |
| `div` after it | 72 | yes | 40 | 72 |
| `pre` | 108, 0 | yes | 60 | 108 |
| `div` after the `pre` | 144 | yes | 80 | 144 |
| nested `blockquote` | 180, 40 | yes | 100, 0 | 180, 40 |
| its inner `blockquote` | 180, 80, 640 | yes | 100, 0, 800 | 180, 80, 640 |

## Suite

`tests/suites/1146-a-blockquote-and-a-pre-have-the-standards-margins.cpp`: the page
above, read by `getBoundingClientRect`.
