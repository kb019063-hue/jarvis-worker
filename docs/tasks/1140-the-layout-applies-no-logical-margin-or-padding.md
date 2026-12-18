# The layout applies no logical margin or padding

Found by the landing session on 15 December 2026 on the page that tried
#1130 (a list has the standard's indent in the layout; Bream), and older
than it: `main` at `cec85c9` answers so without #1130.

`margin-block`, `margin-block-start`, `margin-inline-start`,
`padding-inline`, `padding-inline-start` and `padding-block`, written in
a style attribute or in a rule of a sheet. In Chromium 158 they move and
size the box as their physical twins do. On `main` the computed style
knows them and the layout does not: the box stands where it stood, and a
margin the engine's own sheet gives (the 8px of a `<p>`, the 16px of an
`<h1>`) stays where the page wrote `margin-block: 0`.

| the element, in a block 400px wide, one line of 20px | asked | Chromium 158 | on `main` |
| :--- | :--- | :--- | :--- |
| `<div style="padding-inline-start: 5px">` | where its text begins | 5 | 0 |
| `<div style="margin-block: 3px">` | its top; the height of the block around it | 3; 26 | 0; 20 |
| `<div style="margin-inline-start: 9px">` | its left and width | 9, 391 | 0, 400 |
| `<div style="padding-block: 4px">` | its height | 28 | 20 |
| `<p style="margin-block: 3px">` | its top; the height of the block around it | 3; 26 | 8; 36 |
| `<p class="mb0">` with `.mb0 { margin-block: 0 }` | its top; the height of the block around it | 0; 20 | 8; 36 |
| `<h1 style="margin-block: 0">` | its top | 0 | 16 |

27 lines of the 44 of the control page `lg` are wrong on `main`. The
page and its script are in the note 7751186837 in #1130.

**Met with #1130**, which gives `ul` and `ol` their margins and their
indent in the layout's own sheet and loses no line. With them a list on
which the page wrote `padding-inline-start: 5px` or `margin-block: 3px`
is drawn with the 40px and the 16px of that sheet, where `main` drew it
with none, which was nearer the browser by accident: 4 lines of the page
`ls` that are wrong before and after and farther after. **A page that
takes the indent off its lists with `padding-inline-start: 0` keeps the
indent until this row is closed.**

**Done in Phase 1150** (`docs/phases/1150-the-layout-applies-no-logical-margin-or-padding.md`,
`docs/findings/1150-a-logical-margin-or-padding-was-computed-and-never-moved.md`):
the logical margins and paddings (`margin-block`, `margin-inline`,
`padding-block`, `padding-inline` and their `-start` and `-end`
longhands) write the physical side they name in the writing mode and
direction of the box, in cascade order with the physical spellings, so
the later declaration wins the side and an author `margin-block: 0`
beats the sheet's own margin. Every value the table above asks for
answers as Chromium 158 does, on `lg` and on `ls`, and a page that
takes the indent off its lists with `padding-inline-start: 0` has no
indent. Four of the 27 lines of the control page wait on their own
rows: three on task 873's "Layout has a user-agent sheet of its own"
(the layout sheet gives `blockquote` no margin for `margin-inline: 0`
to beat) and one on where an inline span's rect is measured. Both are
written up in the phase.
