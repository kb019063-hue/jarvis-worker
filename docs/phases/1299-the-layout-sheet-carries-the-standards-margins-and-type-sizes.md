# Phase 1299 — the layout sheet carries the standard's margins, padding and type sizes

Row "Layout has a user-agent sheet of its own" (task 873, row 27), step 2: the
margins, the padding and the type sizes of the standard, for headings, `p`,
`blockquote`, `pre`, lists, `dd`, `small` and the others. The row stays open
for the lines and colours (step 4) and `hr`'s border (step 5); step 1 is
Phase 1229 and step 3 is Phase 1238.

## What was wrong, and what was not

The task's table was measured on 7 December against `main` at `966c74d`. The
phases that landed since had already closed more than half of it: `p`'s
`1em` margins (Phase 1070), the lists' indent and margins (Phase 1130), the
blockquote's (Phase 1146), the italic and monospace families, `body`'s 8px,
and the table cells' 1px padding, which the cellpadding hint has carried into
layout all along (the table's `td, th` row was wrong when it was written).
The probe this phase was written with — the row's own recipe, one wrapper per
element, both engines asked the same way — read the engine before the change
and found the gap narrower than the table: what remained was the six
headings, the `figure`/`dl`/`dd`/`menu`/`dir` margins, the relative sizes,
and the fieldset's and the legend's padding.

## Change

The sheet now carries the standard's own numbers, written as the standard
writes them so the em composition comes with them:

- `h1, h2, h3, h4, h5, h6 { font-weight: 700 }` — h4, h5 and h6 were upright.
- `h1 { font-size: 2em; margin: 0.67em 0 }` through
  `h6 { font-size: 0.67em; margin: 2.33em 0 }` — the old fixed 28/22/18px
  sizes and 16/12/10px margins are gone. The margins are em of the heading's
  own font: a heading inside a 10px host is sized and margined from 10px,
  which a fixed pixel could not do.
- `blockquote, figure { margin: 1em 40px }` — the figure joins the
  blockquote; `pre, listing, dl { margin: 1em 0 }`; `dd { margin-left: 40px }`.
- `ul, ol, menu, dir { margin: 1em 0; padding-left: 40px }` — `menu` and
  `dir` are lists the same way; the nested-list rule is the standard's own
  `:is(ol, ul, menu, dir) :is(ol, ul, menu, dir)` form, which covers every
  pairing of the four, not only `ul` and `ol`.
- `small, sub, sup { font-size: smaller }`, `big { font-size: larger }` —
  the keywords the resolver has parsed since before this row (a sixth off, a
  fifth on), which compose: a small inside a small is smaller again.
- `fieldset { margin-left/right: 2px; padding: 0.35em 0.75em 0.625em }` and
  `legend { padding-left/right: 2px }`. (The fieldset's groove border is a
  border, and borders are step 5's family.)

`td` and `th` needed nothing: the cellpadding hint has answered their 1px in
layout since before this row.

## Measurement

The row's recipe page (one `padding: 1px` wrapper per element, the rendered
width of the same ten letters as the type size), the engine before and after,
against the standard's sheet that `getComputedStyle` answers from:

| element | laid out before | laid out after | the standard's |
|---|---|---|---|
| `h1` | 28px, margins 16px | 32px, 21.44px | 32px, 21.44px |
| `h2` | 22px, 12px | 24px, 19.92px | 24px, 19.92px |
| `h3` | 18px, 10px | 18.72px, 18.72px | 18.72px, 18.72px |
| `h4` | 16px upright, 0 | 16px bold, 21.28px | 16px, 700, 21.28px |
| `h5` | 16px upright, 0 | 13.28px, 22.1776px | 13.28px, 22.1776px |
| `h6` | 16px upright, 0 | 10.72px, 24.9776px | 10.72px, 24.9776px |
| `figure` | 0 | 16px, 40px | 16px, 40px |
| `dl` | 0 | 16px | 16px |
| `dd` | left 0 | left 40px | left 40px |
| `menu`, `dir` | 0, no padding | 16px, 40px | 16px, 40px |
| `small`, `sub`, `sup` | 16px | 13.3333px | 13.3333px |
| `big` | 16px | 19.2px | 19.2px |
| `fieldset` | no margin, no padding | 2px sides, `5.6/12/10/12` | 2px, the em padding |
| `legend` | no padding | 2px sides | 2px |
| `td`, `th` | 1px | 1px (unchanged) | 1px |

`p`, `blockquote`, `pre`, `ul` and `ol` read the same before and after: their
rules were already the standard's, in pixels where the standard writes em.

## The corpora moved not at all

The task expected every corpus page with a heading or a paragraph to move,
and it was measured: `reference-diff` (36 pages, live against Chromium 158)
is 0 of 321 boxes disagreeing, exactly as before, and `reftests` is 367 agree
/ 135 disagree, exactly the base's own numbers and exactly the ledger — no
pair flipped either way, nothing to mend, no ledger to refresh. The corpus
pages pin their styles, which is why they never saw the old sheet's numbers.

In `make test`, two suites that had pinned the old sheet's numbers moved, and
were mended in this pull request: suite 1213's `font: revert` heading now
restores to 36px (2em of its inherited 18px; the old sheet's fixed 28px made
the parent's font invisible), and suite 1229's page pins the margins it
declined to test ("step 2's business", its own comment said) so it keeps
holding only the display question.

## Suite

`tests/suites/1299-the-layout-sheet-carries-the-standards-margins-and-type-sizes.cpp`:
one unpinned page (the sheet itself is under test) read from the layout tree's
computed styles — the six headings' sizes, weights and margins, the ten
blocks' margins and the four lists' padding, the `dd`'s indent, the nested
list's zero vertical margin, the relative sizes, the fieldset's and the
legend's padding — and a second page for the em composition (a heading and a
small inside a 10px host: 20px and 13.4px, 8.3333px).

## Mutations

Each was applied to the sheet, built, and run against the suite; a kill is
the suite failing.

| mutation | result |
|---|---|
| `h1`'s font back to the old 28px | killed — "ua-type h1: font 28, want 32" |
| `h1`'s margin back to the old 16px | killed — the margins assert |
| the bold rule scoped back to h1–h3 | killed — "ua-type h4 ... not bold" |
| the `dd` indent dropped | killed — "ua-type dd" |
| `menu, dir` out of the list rule | killed — "ua-type menu" |
| the nested-list `:is()` margins rule dropped | killed — "ua-type nested" |
| the `smaller` rule dropped | killed — "ua-type the small family" |
| the `larger` rule dropped | killed — "ua-type big" |
| the fieldset padding dropped | killed — "ua-type fieldset" |
| the figure out of the indent rule | killed — "ua-type figure" |

Ten applied, ten killed, none survived.

## Gates

- `reference-diff`: 36 pages, 321 boxes, 0 disagree — the same as the base.
- `reftests`: 502 pairs, 367 agree / 135 disagree, the ledger exactly as it
  was — no pair mended or lost by this change.
- `make test`: 1151 suites (the base's 1150 and this phase's), 0 failures;
  cross-origin 114 checks, 0 failures.
- `make -j1 asan-suite` on this phase's suite passed; `build-asan` removed
  after.
