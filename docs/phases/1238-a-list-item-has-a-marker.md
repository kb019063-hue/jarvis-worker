# Phase 1238 — a list item has a marker

Row "Layout has a user-agent sheet of its own" (task 873, row 27), step 3: a
list item has a marker — `display: list-item` makes the marker box,
`list-style-type` says what is in it (`disc`, `circle`, `square`, `decimal`,
the nesting rules of the sheet), outside the principal box. The row stays open
for the margins, the padding and the type sizes (step 2), the lines, the
background and the colours (step 4), and `hr`'s border (step 5).

## What was wrong

The layout sheet made `li` a plain block (Phase 1130 had given the lists their
indent, but the item drew only its text). `getComputedStyle` answered
`list-item`, `disc` and `decimal` from the standard's sheet, and a `<ul>` drew
bare lines where Chromium draws bullets; an `<ol>` drew no numbers.

## Change

- The layout sheet's block rule no longer names `li`; it says
  `li { display: list-item; }` and carries the list-style rules of the
  standard's sheet: `ol { list-style-type: decimal; }` and the two nesting
  rules (`circle` for a list inside a list, `square` at the third depth).
  `Display` gains `ListItem`, which is block-level for every question that is
  only about the level.
- `ComputedStyle` carries `list-style-type` (it inherits; the initial is
  `disc`), set by the `list-style-type` longhand and by a `list-style`
  shorthand expansion the layout cascade did not have — `list-style: none`
  used to be dropped as unknown and leave the item a `disc`.
- The tree builder gives every `list-item` a marker box: a text box flagged
  `is_marker`, first child of the principal box, carrying the item's inherited
  font and colour. The glyphs are the standard's: `•` U+2022, `◦` U+25E6,
  `▪` U+25AA, each with the space that puts its inline-end edge at the item's
  border edge; `decimal` is the item's number and the `. ` suffix. `none` and
  keywords whose marker is their own text (`lower-alpha` and the rest) make no
  box yet — the four the row names are this change's scope.
- Every flow that lays the principal box's children skips the marker
  (`collect_items`, the block-flow loop, the anonymous-block wrap), and
  `LayoutBox::resolve_list_markers`, run after the layout has been placed,
  numbers the decimal markers (the list-item counter: reset by an `ol`,
  incremented by an `li`, so a nested list's item is 1 of its own and the item
  after the nested list continues the outer count), measures the text and
  places the marker: its inline-end edge at the principal box's border-box
  left edge, its top at the first line box's top. The painter draws the
  marker as the text command it is; a marker whose item established an inline
  formatting context is emitted beside that item's lines, since no fragment
  carries it.

## Measurement

`body { margin: 0; font: 16px/20px monospace }`, Chromium 158 measured 19
December 2026 by pixel-scanning a screenshot (the marker has no DOM
geometry to ask for), against the engine's `--dump-paint`:

| question | Chromium 158 | engine now |
|---|---|---|
| bullet ink, `ul` item | x 23..27, on the first line | the marker's advance box `• ` ends at x = 40, the item's border edge |
| item text | x 41 | x = 40, the item's content edge |
| `li { padding-left: 20px }` | text moves to x = 60; the bullet does not move | the marker is anchored to the border box: it does not move either |
| `ol` item | `1. `, ending at x = 40 | `1. `, ending at x = 40 |
| `list-style-type: none` | nothing | no marker box at all |
| list inside a list | `circle` glyphs | `◦ `, ending at x = 80 |
| the item's colour | the marker's | the marker's (it inherits what inherits) |

The engine's own glyph advance is its own (10px at 16px monospace where
Chromium's is 9.6), so the agreement is the anchor, the content and the
colour, not the pixel column of the glyph.

## Suite

`tests/suites/1238-a-list-item-has-a-marker.cpp`: one page of fifteen items
(discs, a padded item, an `ol`, a nested list, `none` on the list and on the
item, an author `list-style: square` through the shorthand, a coloured item,
an `ol` whose nested list resets its count), read from the layout tree the way
the engine itself reads it (`LayoutTree::build`, the `is_marker` children) and
from the display list. The marker is not script-visible, so this is the only
way a suite can hold it.

## The review's mend

The landing session's first trial of the pull request (against Chromium 158,
`p1238_lists`) lost seven layout readings and drew what Chromium does not:
the marker was a part of the item's intrinsic width — `li_flex1.w`,
`li_flex2.x`, `li_flex2.w`, `li_float.w`, `li_fit.w`, `ib_wrap.w`,
`td_wrap.w`, each ~19px wide — and a `list-item` flex or grid item grew a
marker. Chromium 158 blockifies the children of a flex or grid container
(Display 3 §2.7) and grows no bullet for them, and the marker hangs outside
the principal box, so it is no part of anything's intrinsic width — the
space for it is the list's padding, not the item's content.

Two mends, both held by the suite's own page:

- The intrinsic walk of `min_content_width` and `max_content_width` (seven
  sites: the flex row, the column of items, the inline walk, the float run
  of each of the two) skips a `is_marker` child. A floated list's item is
  laid out at its content's width (28.8984px for three monospace glyphs,
  not 48.1641 with the bullet), the second flex item stands where the first
  item's text ends, and a floated `li` is its own glyphs' width.
- The tree builder grows no marker for a `list-item` whose parent is a flex
  or grid container. The flow items — a floated list's, a floated item's
  own, the normal list's — still carry theirs.

## Mutations

Each was applied, built, and run against the suite; a kill is the suite
failing.

| mutation | result |
|---|---|
| `li { display: list-item }` dropped from the sheet | killed — no marker anywhere |
| the marker anchored to the content box instead of the border box | killed — the padded item's marker moves |
| the `li` increment dropped | killed — the second item is 1 |
| the `ol` reset dropped | killed — every item is 1 |
| the sheet's `circle` nesting rule dropped | killed — the nested items are discs |
| the inline-formatting-context skip of the marker dropped | killed — the marker joined the line and carried the item's text right, which the first run of this mutation survived and the suite then grew the assert for: the item's own text paints at its content edge |
| the `list-style-type` inheritance seed dropped | killed — an `ol`'s items stay `disc` |
| the flex/grid marker skip dropped | killed — a flex/grid item grew a marker |
| the intrinsic `is_marker` skips dropped | killed — the floated list item is 48.1641 wide, its bullet beside its text |

Nine applied, nine killed, none survived. (A first draft of the suite
counted only the painted marker texts; the sixth mutation showed a count
cannot see a marker that leaked into a line, because the leaked fragment
paints `•` without the trailing space the marker box carries — the content
edge assert is what sees it.)

## What else the sheet's first pseudo-class rules found

The nesting rules are the first rules of the layout sheet whose compound
carries a pseudo-class, and matching them found a cost the cascade had been
carrying unseen: `matches_simple_selector` built the element's whole sibling
list — one dynamic cast per child of the parent — before it read any
pseudo-class, so an element under a parent of N children paid N for every
rule with a pseudo-class, whether or not that rule's pseudo-class reads
siblings. The sheet's own two `:is()` rules were the first to pay it on every
element of every page. Measured against a page of 40,000 runs under one
`<p>` (the page `inline_children_know_their_lines_in_a_paragraph_of_any_length`
builds): the render took 2.2 s at 2,000 runs, 10.3 s at 4,000, 41.8 s at
8,000 and 186.7 s at 16,000 — quadratic in the element count — and CI's
"Engine test suites" step was stopped at its 30-minute limit twice, both runs
at the same place, while main's own run of the same step takes 4 minutes 44
seconds.

The sibling list is now built only when the pseudo-class being judged reads
it (`first-child` and its siblings, the `nth-*` of children and of types):
what a branch reads is what it read before, and the same page now renders in
0.5 s at 8,000 runs, 1.0 s at 16,000 and 2.4 s at 40,000 — linear. This is a
change to shared matching code whose witness is the scaling above and the
selector suites, not a mutation: the suite cannot see time. The gates were
run again whole after the fix and stand as listed below; the asan gate runs
the marker suite and, for the matcher's own paths, the `nth-child` suite.

## Gates

- `reference-diff`: 36 pages, 321 boxes, 0 disagree with Chromium — re-run
  after the mend, the same corpus.
- `reftests`: 502 pairs, 366 agree / 136 disagree; the ledger is exactly
  main's 136. (The first run added `background-gradient-subpixel-fills-area`
  to the ledger — its `<ul>` had `list-style: none`, which the layout cascade
  dropped as an unknown shorthand and the item drew a bullet. The `list-style`
  expansion is part of this change, and the pair agrees again.)
- `make test`: 1099 suites, cross-origin 114 checks, 0 failures — run whole
  again after the review's mend, with the suite's mend page in.
- js conformance 1154/1158, dom 678/678, url 1188/1188 — the corpora's
  standing numbers, unchanged.
- `make -j1 asan-suite SUITE=a_list_item_has_a_marker` passed, and with the
  matcher's own paths under the sanitizer,
  `make -j1 asan-suite SUITE=nth_child_formula_parsing` passed;
  `build-asan` removed after.
