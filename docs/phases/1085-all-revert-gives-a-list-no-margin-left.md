# Phase 1085 — `all: revert` gives a list no margin-left

Row "`all: revert` drops what the user-agent sheet sets, except `display`" (task 861)
lists several causes. This phase takes one of them: under `all: revert`, `ul`,
`ol` and `dl` read `margin-left: 40px`. The row stays open for the others.

## What was wrong

`user_agent_value` (`src/js/DomStyleBindings.cpp`) answers the user-agent layer for a
property the reader's own sheet does not spell out. Its `margin-left` answer was
`40px` for `blockquote`, `ul`, `ol` and `dl`. The browser's sheet gives the 40px of
a list to its `padding-left`, and a `dl` has no left margin at all. So a reverted
list read a margin it does not have, and its padding was right beside it.

## Measurement

`all: revert` on each element, against Chromium 158 and jsdom 31 (`margin-left`
and `padding-left`):

| element | Chromium 158 | jsdom 31 | engine before | engine now |
|---|---|---|---|---|
| `ul` | `0px`, `40px` | `0px`, `40px` | `40px`, `40px` | `0px`, `40px` |
| `ol` | `0px`, `40px` | `0px`, `40px` | `40px`, `40px` | `0px`, `40px` |
| `dl` | `0px`, `0px` | `0px`, `0px` | `40px`, `0px` | `0px`, `0px` |
| `blockquote` | `40px`, `0px` | `40px`, `0px` | `40px`, `0px` | `40px`, `0px` |
| `dd` (in a `dl`) | `40px`, `0px` | `40px`, `0px` | `40px`, `0px` | `40px`, `0px` |
| `menu`, `dir`, `figure` | agree | agree | agree | agree |

The plain (unreverted) `ul`, `ol` and `dl` agree with Chromium in every column.

## Change

The `margin-left` answer is now `40px` for `blockquote` only. `dd` and `figure`
are answered by the reader's own sheet already (`dd { margin-left: 40px }`,
`blockquote, figure { margin-left: 40px }`), so they are not in the fallback.

## Layout

Layout is not changed by this phase: the `li` left edge is the same before and
after, for the reverted and the plain list. Layout is not Chromium's either, for a
plain list: the engine puts a `li` at 8px in a `ul` where Chromium puts it at 48px
(the padding is not indented in layout). That is a layout gap of its own, recorded in
the finding and not fixed here.

## Suite

`tests/suites/1085-all-revert-gives-a-list-no-margin-left.cpp`: `ul`, `ol`, `dl`
and `blockquote` under `all: revert`, and a plain `ul`, read by `getComputedStyle`.
