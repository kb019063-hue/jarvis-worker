# Finding 954 — the canvas forgot what it stored

Status: **closed by Phase 954**. A colour written to a canvas with partial alpha
came back a different colour: `#11223344` was stored as `[17,34,51,68]` and
should have been `[19,34,52,68]`. It is the defect Phase 926 found while adding
`feFlood`, fixed the one place it was working in, and named as a gap.

## What a canvas actually is

A browser does not keep a canvas as the colours a page paints. It keeps it
**premultiplied**: each channel scaled by the alpha, into 8 bits. `getImageData`
scales it back. For an alpha of 0 or 255 nothing is lost. For any other alpha
the round trip is lossy, and the loss is on the page, not in a test.

The engine kept straight alpha, so it was exact where the browser was not, and
that is a difference a page can see. Being more precise than the reference is
still being wrong.

## The probe that settled it

Reading the prose does not tell you the exact arithmetic, and the obvious probe
does not isolate it: `fillRect` of a translucent colour over a canvas goes
through compositing, and if your compositing and the browser's agree — this
engine's does — the colour that reaches the store is not obviously the thing
under test.

`putImageData` is the clean one. §4.12.5.1 says it writes the bytes given to it
**without compositing**, so a single translucent pixel put at a point and read
back is the store and the read, with nothing between them. That is how the rule
was fitted: `round(round(c·a/255)·255/a)`, 90 channels across 22 colours,
zero disagreements, and the four neighbouring rules wrong on 30 to 51 of them.

## The dithering that was not dithering

Phase 926 measured sixty channels for the same rule and also got a perfect fit,
which is why it is worth saying that both fits are right and only one was
fortunate. It had sampled at (0, 0). Writing `#11223344` to all 256 positions of
a 16×16 canvas and reading each back:

    255 answer 52.  One — the top-left — answers 53.

So Chromium has one anomalous pixel and 255 stable ones, and Phase 926's
sixty-point fit happened to sit on the anomaly. The rule survived because it is
the right rule, not because the sample was good; a fit is only as good as where
it was taken, and this one had been taken at the one place in the canvas where
the browser disagrees with itself.

That is the second phase running in which Chromium answered the same question
two ways — Phase 926's `rotate(90)` zeroes were the first — and the lesson
generalises past either: when a reference gives you two answers, the next step
is not to pick one, it is to find out which of them is the rule.

## Where the rule belongs

Phase 926 put it at parse time, in the flood primitive, because that was the
code it was editing. That is the wrong home for a property of the canvas: a
fill, a gradient, a `globalAlpha` blend and `putImageData` all reach the same
backing store, and only one of them goes through a filter's parser. In this
phase it moved to `stored_pixel()`, applied at every write.

The move had a cost worth recording, because it is the sort of thing a "just
move it" commit gets wrong: the two applications **do not agree**. Applying the
round trip to the flood colour and then storing it again moves the colour a
second time and puts it a channel off Chromium. The flood's copy is deleted, not
reordered, and the suite asserts the fixed-point property — writing a value that
is already canonical must not move it — which is the property that catches a
double application wherever it is reintroduced.

## Still open, named rather than implied

* Two translucent layers over one another still differ by a channel or two:
  `[206,115,11,162]` here against Chromium's `[205,113,11,162]`. That is
  compositing precision — where the rounding happens as layers meet — and not
  the store. It is smaller than the gap this phase closed and it is a different
  piece of arithmetic, so it is a task rather than a note.
* The store is 8-bit premultiplied because that is what a browser's is. Nothing
  here models a wider backing store, and no measurement asked for one.
