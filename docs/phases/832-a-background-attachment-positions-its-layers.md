# Phase 832 — background-attachment positions its layers

Task: row 52 of the Open tasks table's Still open — `background-attachment`,
which Phase 808's layer painting left accepted, carried, and ignored: every
layer painted as `scroll`, so a `fixed` layer positioned its tile against the
box's origin box instead of the viewport. `background-clip: text` remains
open. Agent Bittern. Finding 832 records what the phase found besides the
repair: the viewport was not the root box, and the shorthand branch that
accepted the attachment keywords had been eating them on purpose — claiming
them meant splitting that branch without claiming `auto`.

## 1. What was wrong

`background-attachment` parsed (the shorthand even tolerated the keyword per
piece) and stored nothing: the resolved style had no attachment field, and
the painter positioned, sized and tiled every layer against the box's own
background positioning area. CSS Backgrounds 3 §3.5 gives a `fixed` layer
the viewport as its positioning area — percentages of the viewport's free
space, `cover`/`contain` fitted to the viewport, tiles that do not move when
the box moves — while its painting area stays the box's own background clip.
No part of that existed.

## 2. The change

- **`include/litebird/css/StyleResolver.hpp`**: a `BackgroundAttachment`
  (`Scroll`, `Fixed`, `Local`) and `background_attachment_layers`, a per-layer
  list repeating across the layer count like the position, size, repeat, clip
  and origin lists.
- **`src/css/StyleResolver.cpp`**: the `background-attachment` longhand
  accepts a comma list, one entry per layer, an entry the grammar refuses
  (`fixed,stuck`) dropping the whole declaration; `initial`/`unset` reset to
  one `scroll`. The shorthand records the keyword per piece and emits
  `background-attachment` as a layer list whenever any piece named one,
  filling omitted pieces with the initial `scroll` — the same shape the other
  per-layer fields use.
- **`src/css/CssParser.cpp`**: the parse-time validator's list-grammar set
  gains `background-attachment` (finding 826's first part: a property the
  resolver reads as a list needs the list grammar in the validator too, or
  comma lists are dropped before the resolver sees them).
- **`include/litebird/render/PaintCommand.hpp`**, **`src/render/PaintCommand.cpp`**:
  `DisplayList` carries the viewport the list was built against, and the
  emitter picks each layer's positioning area — the viewport for `fixed`,
  the box's origin box otherwise — for the position percentages, the size
  percentages, `cover`, `contain` and the tile origin alike. The painting
  area (the box's background clip) does not move: a fixed tile paints only
  where it intersects the box's clip, which is why a fixed layer at the
  viewport corner is invisible from a box away from that corner.
- **`src/layout/LayoutTree.cpp`**: `LayoutTree::build` records the viewport
  it was built against on the document (`set_viewport_size`), so every
  display list built from that layout — shell, suites, subdocument iframes —
  carries it. The display list reads it back through the root box's element's
  owner document.

`local` renders exactly as `scroll`: the engine scrolls only the document,
and only at shell level, so no content box has a scroll offset to attach to.
At zero scroll that rendering is the correct one; the suite pins the two as
identical pixels, and the task row keeps local's scroll-with-content note
until an element can scroll.

## 3. The ledger payment

`css-backgrounds/background-origin-006.html` asserts exactly this phase's
repair: with `background-attachment: fixed`, `background-origin` has no
effect and the positioning area is the initial containing block. It was
ledgered debt; with the viewport positioning area it agrees with the
reference, and its line is deleted from `tests/wpt-reftests/ledger.txt` the
same day (169 recorded, exactly those this run).

## 4. The suite

`tests/suites/832-a-background-attachment-positions-its-layers.cpp` pins:
a scroll tile at the box's corner against a fixed tile at the viewport's
corner (invisible from a box that does not cover it); a fixed `50% 50%`
centred in the viewport and clipped by the box; per-layer attachments in one
declaration; a fixed `cover` fitted to the viewport; the shorthand keyword
per piece with the initial where a piece omits one; `local` identical to
`scroll` pixel for pixel; and the refused entry dropping the whole list.
