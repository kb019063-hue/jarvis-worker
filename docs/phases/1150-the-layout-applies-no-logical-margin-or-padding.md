# Phase 1150 — the layout applies no logical margin or padding

Row 171, task "The layout applies no logical margin or padding", found
by the landing session on 15 December 2026 on the page that tried #1130
(a list has the standard's indent in the layout; Bream). Phase 809 gave
the logical margins and paddings their computed partners and Phase 917
moved the logical insets; this phase moves the margins and paddings,
which Finding 917's write-up named as the branch still missing.

## What was wrong

`margin-block`, `margin-block-start`, `margin-inline-start`,
`padding-inline`, `padding-inline-start` and `padding-block`, written
in a style attribute or in a rule of a sheet, computed through the
declaration map and wrote no field of `ComputedStyle`. Layout reads
those fields, so the box stood where it stood: `padding-inline-start:
5px` began its text at `x = 0`, `margin-block: 3px` left the box at
`y = 0`, and an author `margin-block: 0` lost to the 8px of a `<p>` and
the 16px of an `<h1>` that the engine's own sheet gives — where the
cascade says the author wins. 27 of the 44 lines of the control page
`lg` answered nothing; on `ls`, a list the page took the indent off
with `padding-inline-start: 0` kept the 40px of #1130's sheet.

## Change

`src/css/StyleResolver.cpp`, four places:

- `expand_shorthand` grew `margin-block`, `margin-inline`,
  `padding-block` and `padding-inline` beside the `inset-block`/
  `inset-inline` pair: one value for both sides, two for start and end
  (CSS Logical 1 §3), expanding to the *logical* longhands.
- `inset_physical_side` became `logical_physical_side` and its table
  answers for the margins and paddings too — the same table the read
  path has kept since Phase 809 (`margin_padding_partner` in
  `DomStyleBindings.cpp`), one table on each side of the boundary now.
- `apply_longhand`'s margin branch and padding branch take the eight
  logical longhands and write the physical side the table names, in
  cascade order with the physical spellings. Whichever spelling is
  written later wins the side (CSS Logical 1 §4): `margin-top: 5px;
  margin-block-start: 3px` computes `3px`, the reverse order `5px`,
  as Chromium 158 does. The side follows the writing mode and
  direction the element ends up with, which `resolve_style` settles
  before the block is applied (Finding 917's `settle_axis`).
- `defers_its_percentage` carries the eight names, so a `calc()`
  percentage defers its share to layout as the physical twin's does.

And the CSS-wide keywords, which the first trial sent back (note
7762769115 in #1150): a keyword on a logical name answers for the side
it names, the same answer the keyword gets on the physical longhand.
In `resolve_style` the rollback (`apply_reverted`), the `all` loop's
`value_for`, and the shorthand form `margin-block: revert` (which is
the two longhands it expands to) ask the map for the physical name; in
`DomStyleBindings.cpp` the computed readback's rollback and inherit
walk do the same, the partner table answered in both directions so the
sheet lookup keeps the physical spelling.

No layout file needed a change: the boxes read the same fields they
always did, and the fields now carry the mapped values.

## Measurement

The control page `lg` of note 7751186837 in #1130 (each case in a 400px
block with `overflow: hidden`, one 20px line), Chromium 158 and the
engine before and after:

| the element | asked | Chromium 158 | before | now |
| :--- | :--- | :--- | :--- | :--- |
| `<div style="padding-inline-start: 5px">` | where its text begins | 5 | 0 | 5 |
| `<div style="margin-block: 3px">` | its top; the height of the block around it | 3; 26 | 0; 20 | 3; 26 |
| `<div style="margin-inline-start: 9px">` | its left and width | 9, 391 | 0, 400 | 9, 391 |
| `<div style="padding-block: 4px">` | its height | 28 | 20 | 28 |
| `<p style="margin-block: 3px">` | its top; the height of the block around it | 3; 26 | 8; 36 | 3; 26 |
| `<p class="mb0">` with `.mb0 { margin-block: 0 }` | its top; the height of the block around it | 0; 20 | 8; 36 | 0; 20 |
| `<h1 style="margin-block: 0">` | its top | 0 | 16 | 0 |

And the `ls` lines the row owns (the same note), where the page's
logical declaration beats `padding-left: 40px` and `margin: 16px 0`:

| the line | Chromium 158 | before | now |
| :--- | :--- | :--- | :--- |
| `ul padding-inline-start: 5px` — `li 1: left and width` | 5, 395 | 40, 360 | 5, 395 |
| `ul margin-block: 3px` — the height of the whole | 26 | 52 | 26 |
| `ul margin-block: 3px` — `ul 0: top and height` | 3, 20 | 16, 20 | 3, 20 |
| `ul margin-block: 3px` — `li 1: top and height` | 3, 20 | 16, 20 | 3, 20 |
| `ul padding-inline-start: 0` — `li 1: left` | 0 | 40 | 0 |

The probes of the trial, `lg.html`/`lg.js` and `ord.html`/`ord.js`, run
under `tools/watch/chrome.sh` and `build/litebird --run-script`, answer
Chromium 158 line for line on every line the row asks.

## The lines that wait on their own rows

Four of the 27 lines the note lists answer none the same yet:

- three of a `<blockquote style="margin-inline: 0">`, whose 16px top
  and bottom stand in the browser because the browser's sheet gives
  `blockquote` a margin. The layout sheet gives it none (the computed
  style's twin sheet does, `1em 40px`), and until task 873's row
  "Layout has a user-agent sheet of its own" gives the element its
  margins there is nothing for `margin-inline: 0` to beat. The engine
  lays an author `margin: 16px 40px` on a blockquote out as the
  browser does;
- one of an `<h1 style="margin-block: 0">`, `the text in it: 0 -9`,
  which is where an inline span's rect is measured: the browser
  reports the font's box, 9px above the 20px line at 32px, and the
  engine reports the line's (seen at this pull request). The line's
  asked value — the `h1`'s top — answers 0 here;
- the `rtl` indent lines of `ls` and `rv`, where the user-agent sheet
  writes `padding-left: 40px` and the browser writes
  `padding-inline-start: 40px`, which is the right side in `rtl`.
  That spelling is the list row's follow-up (#1130's, task 873), not
  this one's.
