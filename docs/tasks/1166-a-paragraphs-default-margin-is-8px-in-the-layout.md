# A paragraph's default margin is 8px in the layout

Found by the landing session on 16 December 2026 on the pages that tried
#1150 (the layout applies a logical margin or padding; Ptarmigan), and
older than it: `main` at `9bd1a3a` answers so without #1150.

HTML's Rendering section gives `p` `margin-block: 1em`. On `main` the
computed value says so (`16px` at the default size) and the layout has
8px: the user-agent sheet of the layout
(`default_user_agent_stylesheet` in `src/css/StyleResolver.cpp`) writes
`p { margin: 8px 0 }`.

| asked | Chromium 158 | on `main` |
| :--- | :--- | :--- |
| a plain `<p>` in a block whose content begins 1px down (the page `rv`): its top; the top of what comes after | 17; 53 | 9; 37 |
| a paragraph first in a body with `padding: 1px` (the page `pm`): the paragraph; the block after | 9,25; 9,61 | 9,17; 9,45 |
| its computed `margin-top` and `margin-bottom`, on both pages | `16px`, `16px` | `16px`, `16px` |

Seen beside it on `rv` and not counted below: an `h3` has 10px above and
below in the layout where its margin computes to `18.72px` (its top at
19.72 in the browser, at 11 on `main`).

**Landed with #1150 under the rule of 14 December 2026**
(`docs/rules/landing.md`, "What a pull request shows and did not make").
#1150 makes the layout apply `margin-block-start`, `margin-block-end` and
their kin. A paragraph with one of its two block margins set by a logical
name was right on `main` by chance in what comes after it: `main` dropped
the declaration and had 8px on each side, which add up to the browser's 0
and 16. With #1150 the declared side is the browser's and the other side
is `main`'s 8px. 6 lines are lost at `06e31ef`:

- on `lg`, `<p style="margin-block-start: 0">`: the height of the whole is
  36 in the browser and on `main`, 28 with #1150;
- on `rv`, a `<p>` with `margin-block-start: unset`, `initial` and
  `inherit`: what comes after is at 37 in the browser and on `main`, at 29
  with #1150;
- on `pm`, in the document with a doctype and in the almost-standards
  one, a sheet with `p { margin-block-end: 0 }`: the block after is at
  8,36 in the browser and on `main`, at 8,28 with #1150.

The control is the plain paragraph of the table, which `main` and #1150
answer alike. `lg` has 44 lines, 25 mended and 1 lost; `rv` 987, 172
mended and 3 lost; each of the two `pm` documents 2,208, 9 mended and 1
lost. The pages, the control and the counts are in the note of 16 December
in #1150 that says it holds.

**Still open:** a paragraph has its em above and below in the layout.
#1070 (Sandpiper, "A paragraph's top margin is its own em") is at work on
exactly this and changes the sheet's rule to `margin: 1em 0`. The pull
request that lands that closes this row.
