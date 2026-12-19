# Finding 1212 — the rectangle is the content area, and `line-height` moves it

**Finding 1212.** An inline element's `getBoundingClientRect()` was the union of
its line-box fragments, and a fragment was the whole line box, so a span in a
`font: 10px/12px monospace` line was `12px` tall and the same span at
`line-height: 30px` was `30px`. Chromium 158.0.8127.0, measured in
`build/reference`, answers `11px` for both: the rectangle is the box's content
area — the face's ascent and descent, each rounded to a whole pixel — and CSS
2.1 §10.8.1 puts half of the leading above that area and half below it, so
`line-height` moves the box without resizing it.

Two things follow that the row did not say. The vertical padding and border
stand outside the content area, so a bordered inline reports `17px` and not
`12px`; and the area's top is a whole pixel, floored — `9.5` is `9`, `4.5` is
`4` — which is what a landed suite of #1150's already held, since its
`padding-block: 4px` case puts a span's top at `4` with the content area `0.5`
into the line. The engine's letters are its face's (`6.02051px` against
Chromium's `6.03125px`), and so is this height: the suite pins the relations
— three line-heights, the padded box, the bordered box, the inline that holds a
block — and not the pixels, because CI's monospace is not this sandbox's.

What is left of the row: on a line of two font sizes the smaller span's top is
`39` where Chromium has `40`, the inline formatting context's fractional
baseline for a `20px` fragment; and `Range.getClientRects()` still answers
nothing. The painted band of an inline's background is still the line box
(row 135), which this phase did not touch: `make reftests` is `365 agree, 137
disagree` on both builds.
