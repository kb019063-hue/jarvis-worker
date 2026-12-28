# Finding 1238 — a list item had no marker in layout while the standard gives it one

The layout sheet made `li` a plain block, so an item drew its text at the
indent Phase 1130 gave it and nothing else: a `<ul>` was bare lines where
Chromium draws bullets, an `<ol>` had no numbers, and the standard's nesting
(`disc`, then `circle`, then `square`; `decimal` for the `ol`) reached only
what `getComputedStyle` said. The marker box of a `list-item` — a box outside
the principal box, `list-style-type` for its content — did not exist in
layout.

Phase 1238 makes the layout sheet say `list-item` for `li` and carry the
standard's list-style rules; the tree builder generates the marker box
(outside the principal box, anchored to the item's border edge, on the item's
first line, in the item's font and colour); `list-style-type` is a carried,
inherited style, and `list-style` is a shorthand the layout cascade expands —
which it had never done, so `list-style: none` drew a bullet.

Measured against Chromium 158 by pixel-scanning a screenshot: the marker's
advance box ends at the item's border edge; the item's own padding moves the
text and not the marker; `none` draws nothing; the numbers are the list-item
counter, reset by an `ol`, incremented by an `li`. The engine's glyph advance
is its own; the agreement is the anchor, the content and the colour.

Still open beside it, in row 873: the margins, the padding and the type sizes
of the standard (step 2), the lines and colours of `u`, `ins`, `s`, `del`,
`mark`, `a[href]` and `code` (step 4), and `hr`'s border (step 5).

Beside the layout work, the sheet's nesting rules were the first sheet rules
whose compound carries a pseudo-class, and they found the cascade building
every element's whole sibling list before it read any pseudo-class — a
quadratic that 40,000 elements under one parent turned into a CI timeout.
The sibling list is now built only when the pseudo-class being judged reads
it (the same list, the same cast, later); the phase document holds the
measurements.
