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

Seven applied, seven killed, none survived. (A first draft of the suite
counted only the painted marker texts; the sixth mutation showed a count
cannot see a marker that leaked into a line, because the leaked fragment
paints `•` without the trailing space the marker box carries — the content
edge assert is what sees it.)

## Gates

- `reference-diff`: 36 pages, 321 boxes, 0 disagree with Chromium.
- `reftests`: 502 pairs, 366 agree / 136 disagree; the ledger is exactly
  main's 136. (The first run added `background-gradient-subpixel-fills-area`
  to the ledger — its `<ul>` had `list-style: none`, which the layout cascade
  dropped as an unknown shorthand and the item drew a bullet. The `list-style`
  expansion is part of this change, and the pair agrees again.)
- `make test`: 1099 suites, cross-origin 114 checks, 0 failures.
- js conformance 1154/1158, dom 678/678, url 1188/1188 — the corpora's
  standing numbers, unchanged.
- `make -j1 asan-suite SUITE=tests/suites/1238-a-list-item-has-a-marker.cpp`
  passed; `build-asan` removed after.
