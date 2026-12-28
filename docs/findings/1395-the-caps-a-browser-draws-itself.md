# Finding 1395: the caps a browser draws itself

Phase: [1395](../phases/1395-small-caps-a-font-does-not-have-are-synthesized.md).

## The finding

The standard describes a capability and stops at the edge of the font, and a
browser does not stop there. CSS Fonts 4 §6.2 says `font-variant-caps:
small-caps` asks for the `smcp` feature — full stop, nothing about a face that
has none. Chromium, asked for the same declaration on a face with no `GSUB` at
all, draws small capitals anyway: 37.813px where the plain text is 24px, on a
page whose standard-conforming answer would be 24. A browser is where a page is
read, so *the fallback is part of the property* even though no sentence in the
specification says so.

The shape of the defect is not the shape of Phase 1349's. There the property
asked the font for nothing; here it asks and gets nothing back, and what is
missing is a step that belongs to nobody in particular — not the cascade (there
is no value it does not carry), not the shaper (there is no feature to select),
not the painter (it draws what it is given). It is the renderer's willingness to
draw a glyph that the face did not supply, and it exists in a browser because
somebody decided a page should look like the author asked for.

Reading it out of the browser rather than out of the specification mattered
three times, and every one of them is a number this phase would have got wrong
by reasoning:

- **The factor is not the same for petite.** `petite-caps` names `pcap`, and a
  synthetic petite capital would plausibly be smaller than a synthetic small
  one. Chromium draws both at 7/10, to the pixel: 37.813 either way.
- **The size is rounded to a whole pixel, not a fraction.** 14.7px of type
  would measure 44.1px for `abf`; the browser reports 45.016 at 21px, which is
  three glyphs at 15px and one 1/64 of `LayoutUnit` slack. A fractional factor
  is the natural implementation and it is wrong by half a pixel per glyph.
- **`unicase` scales everything except the lowercase.** The keyword means "use
  lowercase forms for capitals" to a reader; Chromium keeps the capital's glyph
  and shrinks it, and shrinks the digits and the space with it, leaving only the
  letters that were lowercase at their full size. A face with a real `unic`
  feature is the case the property is for; this is what happens to one without.

## What it is not

- It is not a claim about the property on a face that *has* the feature. That
  face is Phase 1349's, and its glyphs are drawn at the size the font drew them
  — the fixture from that phase measures 36px under `small-caps` here, where
  synthesis would make it 37.8.
- It is not a claim about a face with *some* of the six. The plan is per
  feature, but no fixture has `smcp` without `c2sc`, so what Chromium does with
  the digits under `all-small-caps` on such a face is a guess, recorded as open.
- It is not a claim about Canvas. `ctx.fontVariantCaps` still selects no face,
  so the canvas answers the older way.
- It is not a claim that the synthesis matches the browser to the pixel. It
  matches it to the 1/64 that `LayoutUnit` snapping puts between the two
  implementations; the suite asserts the engine's own number and Chromium's
  inside that slack, and says so at every case.

## The number that made it visible

`abf` at 20px on a face with no `GSUB`: this engine drew 24px, Chromium drew
37.813. The difference is not a small one — it is the difference between three
lowercase letters and three small capitals, which is the whole point of the
declaration — and after this phase the same page is 37.8px here and 37.813 in
the reference. The remaining 0.013 is the browser's `LayoutUnit` and not a
disagreement: the same gap appears, per glyph, on every run in this suite.
