# Phase 1221 — the elements the standard makes blocks are blocks in layout

Row "Layout has a user-agent sheet of its own" (task 873, row 27), step 1: the
elements that are blocks in the standard are blocks in layout. The row stays open
for the margins, the padding and the type sizes (step 2), the list markers
(step 3), the lines, the background and the colours (step 4), and `hr`'s border
(step 5).

## What was wrong

The layout user-agent sheet's block rule
(`default_user_agent_stylesheet`, `src/css/StyleResolver.cpp`) named `div`, `p`,
the six headings, `ul`, `ol`, `li`, `pre`, `blockquote`, `details`, `summary` and
the six sectioning elements — and nothing else. `getComputedStyle` reads the
standard's sheet (`kElementDefaults`, `src/js/DomStyleBindings.cpp`), which says
`block` for `form`, `aside`, `figure`, `figcaption`, `fieldset`, `legend`, `dl`,
`dt`, `dd`, `address`, `center`, `hgroup`, `menu`, `dir`, `search` and `listing`
besides. So `<form>a</form><form>b</form><aside>c</aside>` drew as one line,
`abc`, while a script was told each of the three is `block`, and `<hr>` had no box
at all (its rect was all zero).

## Change

One rule grows by three lines: the block rule in `default_user_agent_stylesheet`
names the sixteen elements and `hr`. `getComputedStyle` is unchanged — the
standard's sheet already said this, and that is the defect: layout read a
different sheet than the one scripts are answered from. No margins or padding
come with the change; that is step 2's business, and the row's own acceptance
splits the two.

## Measurement

`body { margin: 0; font: 16px/20px monospace }`, Chromium 158 measured 19 December
2026 against the engine before and after (top, left in CSS px):

| element | Chromium 158 | engine before | engine now |
|---|---|---|---|
| first of `<form>a</form><form>b</form>` | 8, 8 | 8, 8 (one line `ab` with the second and the aside) | 0, 0 |
| second `form` | 27, 8 | — (on the same line) | 20, 0 |
| `aside` after them | 46, 8 | — (on the same line) | 40, 0 |
| `figure`, `figcaption`, `fieldset`, `legend`, `dl`, `address`, `center`, `hgroup`, `menu`, `dir`, `search` | each a stacked full-width box, margins between | inline, one shared line | each a stacked full-width box, no margins |
| `<dl><dt>term</dt><dd>def</dd></dl>` | `dl` 209 (h 38), `dt`/`dd` on consecutive lines | `termdefinition` on one line | `dl` two lines tall, `dt` above `dd` |
| `hr` between two paragraphs | 8, 35, 784×2 (margins 8, border 1px inset — steps 2 and 5) | rect all zero | a full-width box in the flow between the paragraphs, at its own line |

Every pair of the same element in Chromium 158 stands one line below its partner;
in the engine before, every pair stood on one line; in the engine now, every pair
is stacked. What still differs is margins and padding only — the row's step 2.

One reftest pair stopped disagreeing with Chromium and left the ledger through
`make reftests-write`: `css-backgrounds/fieldset-inset-shadow.html` — a `fieldset`
that is inline paints its inset shadow in a line box; a block one paints it as
Chromium does.

## Suite

`tests/suites/1221-the-elements-the-standard-makes-blocks-are-blocks-in-layout.cpp`:
one page, thirteen pairs of the same element, a `dl`, and an `hr` between two
paragraphs; one eval gathers every rect and every computed `display` at one
layout state. The discriminator is the row's own recipe: two of the element after
each other are on one line exactly when layout takes them for inline. A column of
single elements cannot do that job — an inline `listing` that follows a
full-width block still lands alone on a line (width 10, the text's own), and an
inline `hr` lands on the next paragraph's line box — so a first draft of the
suite that checked a column survived both of those mutations; the pairs see them.

## Mutations

Each was applied to `src/css/StyleResolver.cpp`, built, and run against the suite;
a kill is the suite failing.

| mutation | result |
|---|---|
| `form` dropped from the block rule | killed — `form2` beside `form1` |
| `listing` dropped | killed — `listing2` beside `listing1` |
| `hr` dropped | killed — the paragraph after the `hr` joins its line |
| `aside`, `figure` dropped | killed |
| `aside`, `figure`, `figcaption` dropped | killed |
| the whole addition turned to `display: inline` | killed — every pair collapses to one line |

Six applied, six killed, none survived.

## Gates

- `reference-diff`: 36 pages, 321 boxes, 0 disagree with Chromium.
- `reftests`: 502 pairs, 366 agree / 136 disagree, and the ledger records exactly
  this run — one pair fewer than before (the `fieldset` one above), none new.
- `make test`: 1090 suites, cross-origin 114 checks, 0 failures.
- js conformance 1154/1158, dom 678/678, url 1188/1188 — the corpora's standing
  numbers, unchanged.
- `make -j1 asan-suite SUITE=tests/suites/1221-the-elements-the-standard-makes-blocks-are-blocks-in-layout.cpp`
  passed; `build-asan` removed after.
