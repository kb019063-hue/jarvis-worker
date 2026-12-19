# Finding 1218 — The computed cascade did not know the layers

- **Phase:** [1218 — `getComputedStyle` ranks a rule by the cascade layer it stands in](../phases/1218-getcomputedstyle-ranks-a-rule-by-its-layer.md)
- **Task:** [What is painted and what `getComputedStyle` says disagree about cascade layers, `revert-layer` and `revert`](../tasks/999-what-is-painted-and-what-getcomputedstyle-says-disagree-about-layers.md) (row 88)
- **Suite:** `tests/suites/1218-a-layer-decides-what-is-computed.cpp`
- **Date:** 2026-12-19

## Root cause

`@layer` is not a specificity, and the computed cascade treated it as nothing.

`compute_block` pushed every matched declaration with three things — the origin
it came from, its specificity, and its position — and sorted by exactly those.
The origin is the cascade's *origin* (author, author `!important`, the style
attribute), not the layer: `int layer` in `Matched` is that origin's rank, and
the name it carries is a trap that this phase walked into before reading it
twice. A `@layer a { … }` block was walked like a `@media` that always matched,
which is right for *whether* its rules apply and wrong for *where they rank*.

So a rule in a layer was ranked by its specificity alone. `#p` inside `@layer a`
beat `.p` outside it, when CSS Cascading 5 §6.4.4 puts every layered
declaration below every unlayered one of the same origin, and an earlier layer
below a later one:

```html
<style>@layer a { #p { color: rgb(255,0,0) } } .p { color: rgb(0,0,255) }</style>
<p id=p class=p>
```

`--dump-paint` answered `#0000ff`, which is Chromium 158's colour; 
`getComputedStyle(p).color` answered `rgb(255, 0, 0)`. The page was painted one
colour and read as another.

## What the ordering has to be

- **A layered declaration ranks below an unlayered one of the same origin**,
  and for the author origin's `!important` declarations, above it — the whole
  order reverses, so an early layer's `!important` cannot be overruled by a
  later layer's, nor by one written outside every layer.
- **An earlier layer ranks below a later one**, and the order is the order the
  layers first appear in the cascade, not the order of the rules inside them:
  `@layer a, b;` two blocks later decides which of `a` and `b` wins.
- **A layer ranks above the layers nested inside it.** `@layer a { @layer c {
  #p { color: A } } .p { color: B } }` answers `B` in Chromium: for a nested
  layer, "later" is not the whole story, and an implementation that ranks by
  first appearance alone gives the nested rule the win. This was measured after
  the first cut of this phase got it wrong, and it is why the layer is kept as
  a path rather than one number.
- **The layer order is a document's, not a sheet's**, and it is built in the
  order the cascade takes the sheets: an `@import` at the import's place, a
  `<style>` in tree order, then `document.adoptedStyleSheets`.

## `revert-layer` follows from it

A cascade that does not know the layers cannot answer `revert-layer` either, and
this one answered it as `unset`: row 6, `@layer a { #p { color: A } } @layer b {
#p { color: revert-layer } }`, read `rgb(0, 0, 0)` where the browser reads `A`,
and row 7, the same keyword in a style attribute, read black where the browser
reads the sheet's `A`.

What it cost to get right is the *identity* of the value being rolled back to.
Applying the layers in their order means the value below is the one the block
already holds — except that the block holds the user-agent defaults too, and
holds values from earlier origins, and `revert-layer` on a declaration of no
layer must not roll back to another declaration of no layer (row 8: two
unlayered rules, and the browser rolls past the author origin to black). So the
loop keeps, for every property it stores, the origin and the layer path it came
from, and rolls back only to a strictly lower one. The first attempt did not, and
row 8 — which had been right — went wrong; the row's own table caught it before
the suite did.

## The same keyword, where the colour is

The painting cascade knew the layers and answered `revert` in its own loop, so
rows 8 and 9 were the other disagreement, the other way round: `#p { color: A }
#p { color: revert-layer }` and `#p { color: A } .p { color: revert!important }`
were painted `A` where the browser paints black. The reason was not the loop but
where `color` is settled: `color` and `color-scheme` are resolved above the loop,
by a pass that applied each declaration in order, so a keyword among them was
applied as a value and the declaration before it stood.

Walking them where `apply_reverted` and the layer ranks are in reach is the
whole fix, with one condition: the last declaration applied must rank *strictly*
below the keyword's, or the rollback passes out of the author origin. The style
attribute is the author origin's top tier and the sheet's layers are below it,
which is why row 7 rolls back to `A` and row 8 does not roll back at all. Applying
the keyword unconditionally is the obvious fix and it breaks rows 6 and 7 —
measured, not guessed.

### Two things the landing session found

The first look at this head measured five cases the row's table does not have,
and two of them were wrong in both walks:

- **`color` is inherited, and what a rollback lands on out of the author origin
  is `unset`.** Three spans under `<div style="color: rgb(160, 40, 180)">` —
  one with `color: revert-layer` inside a layer, one with `color: revert`, one
  with `color: revert-layer` in the style attribute — read and painted black
  here and the parent's colour in Chromium. `apply_reverted` answers `initial`
  when the user-agent sheet says nothing, which is right for `display` and wrong
  for every inherited property; it is finding 893's trap, met a second time from
  a new direction.
- **`revert-layer` rolls back past a whole layer, not past one declaration.**
  `@layer a { #p { color: A } } @layer b { #p { color: B } #p { color:
  revert-layer } }` answers `A`: the keyword's own layer holds `B`, and `B`
  rolls back with it. Both cascades were keeping one place per property, so the
  keyword saw `B` as the value below and rolled past the author origin instead.
  Each now keeps the values it has stored for the property, in cascade order,
  and a rollback discards everything at or above the keyword's own place — in
  the painted cascade one list per importance, because an `!important`
  declaration does not land on a normal one.

## The rule this leaves

What is painted and what is computed are two implementations of one cascade,
and each can know something the other does not. When a row says they disagree,
the disagreement is a measurement of both — and the fix belongs to whichever one
the references disagree with, measured against Chromium 158 rather than against
the other implementation here.
