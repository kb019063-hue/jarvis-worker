# Finding 930 — the filter that ignored its input

Status: **closed by Phase 930**. A local Canvas SVG filter could hold a
`feGaussianBlur` or a `feOffset`, and `<feFlood>` was refused. Both of those
primitives read `SourceGraphic`; `feFlood` is the first that throws it away,
and that is exactly the property the subset had never had to represent.

## The two readings, and why only one is right

"`feFlood` ignores its input" is a sentence that can be implemented two ways,
and they differ in what the page sees:

* **Repaint the source.** Where the drawing was opaque, put the flood colour
  instead. The shape survives; it changes colour.
* **Cover the region.** Put the flood colour everywhere, and forget what was
  there. The shape is gone.

Both are consistent with the words. The second is what a browser does. With
`url(#f1)` active and `ctx.fillRect(2, 2, 4, 4)` under it, Chromium answers
`[0,255,0,255]` at (4, 4) — inside the rectangle — and `[0,255,0,255]` at
(9, 9), which the rectangle never touched. The red source is nowhere in the
result: not blended under the flood, not visible through a half-opaque one.
At `flood-opacity="0.5"` the answer is `[0,255,0,128]`, and the `0` is the
whole point — red does not show through, because the input was never read.

A test written from the first reading would pass on the rectangle and fail
nothing else, because the only pixels it looked at were the ones the two
readings agree on.

## The colours that change when nobody is drawing

The interesting number in this phase is not the flood at all. `#11223344`
comes back from Chromium as `[19,34,52,68]`, not `[17,34,51,68]`.

The first hypothesis was that the flood path was doing something to it. It is
not: the same colour through a plain `fillRect` with `filter: none` answers
`[19,34,53,68]`. The colour is being changed by the browser's compositing, not
by the filter, and the filter merely passes the changed value along.

Twenty colours at four alphas, sixty channels, one rule reproduces all of
them:

    round(round(c * a / 255) * 255 / a)

Premultiply into 8 bits and back — the buffer a filter graph works in. The
neighbouring rules do not fit: floor at the premultiply step misses 18 of the
60, floor at the unpremultiply step misses 26, and an exact double-precision
round trip with no 8-bit store misses 27. That spread is what makes the fit
believable rather than lucky; a rule that matched one colour and lost sixteen
others is a guess, and this one loses none.

The blue channel of that particular colour is where the story gets honest.
Chromium answers `52` at (0, 0) and `53` at (5, 5) for the *same* flood in the
*same* image. That is dithering. There is no number to match, so the suite
asserts the fitted rule and says so in the comment, rather than pinning a
value that would be a coin flip against a future browser.

This is the second time in two phases that asking the reference twice about
the same thing gave two answers; the first was `rotate(90)`'s exact zeroes.
The habit worth keeping is not "measure the reference", it is "measure it
twice and find out which of the two answers is a rule".

## Where the environment had to go

`flood-color` takes the CSS `<color>` grammar, which means `currentcolor`, and
`currentcolor` is the canvas element's computed colour — the same environment
`drop-shadow()` resolves against. `parse_svg_filter_reference` did not have
one. Phase 571 had already built the `FilterEnvironment` and Phase 843 had left
the SVG reference path without it, which was invisible while only blur and
offset were supported, since neither takes a colour.

So the parameter was threaded through. The alternative — a second colour
parser that guesses black — would have compiled, passed a suite that never
spelled `currentcolor`, and been wrong on the one page that used it.

## Still open, named rather than implied

* **A plain semi-transparent fill does not match Chromium.** `[17,34,51,68]`
  here, `[19,34,52,68]` there. The flood path now applies the premultiplied
  round trip; the ordinary fill path does not. Fixing that is a compositing
  task, and it should be measured the same way — sixty channels, not one.
* Filter chains, other primitives, named results, and `feFlood`'s own filter
  region attributes remain unsupported, and are refused rather than
  approximated.
* The subset refuses an opacity outside `[0,1]` where Chromium clamps it. That
  is the subset's policy since Phase 843 — refuse what cannot be honoured
  exactly — and it is worth revisiting as a policy rather than primitive by
  primitive.
