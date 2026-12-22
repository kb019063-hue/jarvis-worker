# Finding 1349: the property that asked the font for nothing

Phase: [1349](../phases/1349-font-variant-caps-asks-the-font-for-its-caps.md).

## The finding

`font-variant-caps` was answered and not obeyed, and the way it was answered
hid that it was not obeyed. This engine's `getComputedStyle` echoes a
declaration it recognises, so a page that wrote `font-variant-caps: small-caps`
read `small-caps` back out of the object model -- the right string, from the
right element, on a page whose glyphs were the wrong ones. A computed value is
the one thing about a property that a test can check without drawing anything,
and here it was checkable and correct while the capability behind it did not
exist. That is the shape of defect this phase's row was waiting on: *no small
caps* does not mean the property is missing, it means the property is complete
everywhere except where the font is asked.

Nothing in the font layer had to be invented for it. `GSUB` single
substitution has been implemented since Phase 93 and contextual lookup since
Phase 119; the shaper carries a per-glyph feature mask (`kGsubFeatLiga`,
`kGsubFeatCalt`, …) so that a lookup applies only where a run asked for it, and
the cascade already shipped one byte of those bits from
`font-variant-ligatures` through layout, paint and `DrawTextCommand`. What was
missing was six bits and the tags that set them: the `GSUB` plan builder gave a
feature tag a bit only for the tags it knew, and `smcp` was not one of them, so
its lookups were planned with `kGsubFeatNone` and always skipped. One
`else if` per tag, one OR per run, and the face starts answering.

## What it is not

- It is not a claim about fonts that have no `smcp`. Chromium synthesises small
  caps by drawing uppercase glyphs smaller; this engine now draws exactly the
  glyphs the font substituted and nothing else, so a font without the feature
  draws its lowercase letters at full size. That is the fallback, not the
  property, and it is filed as a task rather than claimed here.
- It is not a claim that `font-variant-caps` covers `font-variant`'s other
  components. `historical-forms`, the numeric groups and the east-asian ones
  are still accepted by the shorthand and dropped, as they were.
- It is not a claim about variable fonts or instancing. A caps feature is a
  `GSUB` lookup in a static face; nothing here interpolates anything.
- It is not a claim about Canvas. `ctx.fontVariantCaps` is a separate consumer
  with its own attributes and its own row, and it still selects no face.
- It is not a measurement against Chromium. The reference here is HarfBuzz on
  the same bytes, which is the implementation that decides what the feature
  does; a browser would add its synthesis fallback on top of it, and that is
  precisely the part this phase leaves open.

## The number that made it visible

With the fixture the phase builds, `abfAB` at 20 px measures 100 px with the
declaration and 100 px without it -- before the phase -- because the
declaration reached no consumer. After it the same page measures 76 px for
`small-caps` and 60.8 px for `all-small-caps`, and the difference between the
two is exactly the `c2sc` half: 620 against 1000 units on the two capitals. A
width is the honest witness for a glyph substitution: it cannot be produced by
a reader echoing the right string, and it cannot be produced by a shaper that
found the feature and forgot to ask the font for it.
