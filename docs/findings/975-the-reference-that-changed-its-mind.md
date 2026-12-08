# Finding 975 — the reference that changed its mind

Status: **closed by Phase 975**. Two translucent canvas layers were up to six
channels out from Chromium, and the reason they were hard to fix was not the
arithmetic: it was that Chromium gives two different answers for the same
drawing depending on how many times the canvas has been drawn on.

## The gap

Phase 954 gave the canvas a premultiplied store. One translucent layer over an
opaque one was exact. Two translucent layers were not — worst at low alpha,
`[114,68,52,49]` where the browser says `[114,68,47,49]` — because the
composite still did its work in straight alpha: divide the destination by its
alpha, blend, multiply back. In a premultiplied buffer a faint channel is small
(51 at alpha 26 is 5), so that round trip destroys exactly the value the sum
needs.

## The loop, and how long it took to see it

Six models were fitted against a canvas that was drawn on and read repeatedly:
straight-alpha, 8-bit premultiplied, float premultiplied, a quantised store, and
two rounding variants. None reached better than 24 of 48, and the misses were
always the faint cases. Each fit was reasonable; together they were a search
through rounding taste for a rule that was not rounding at all.

The probe that ended it is three lines: **draw the same thing twice and compare
the answers.**

    draw(); read -> 114
    draw(); read -> 114
    draw(); read -> 109
    draw(); read -> 109

Chromium changes its answer on the third draw and keeps it. It is stable across
runs and across read methods, so it is not noise — it is a real behaviour of the
browser, and it means the earlier fits had been scoring themselves against
whichever draw they happened to sample.

That is the same mistake, three phases running, in three costumes: `rotate(90)`
whose exact zeroes looked like a tolerance (Phase 884), a dithered pixel
sampled as if it were the colour (Phase 954), and now an answer that depends on
how many times it has been asked. The habit that catches all three is not "ask
the reference", it is **ask it twice, in the same way, and see whether it
agrees with itself** — before fitting anything to it.

## What the answer is, when asked cleanly

On a fresh canvas per case the browser is stable, and the stable answer is the
one a premultiplied composite produces: 48 two-layer cases, 22 store cases, 70
of 70 exact, zero delta. So the fix was not to chase the second answer; it was
to compute the thing properly.

That distinction is worth naming because it decides the goal. Matching Chromium
draw-for-draw would mean modelling its instability, and there is nothing to
model — it is a cache changing state. Computing the composite in premultiplied
space is correct on its own terms, agrees with the browser wherever the browser
is stable, and gives the same answer on a canvas drawn once or a thousand times.
A deterministic engine should prefer the second.

## The second lesson: the reference was stable, and there were still three numbers

The landing session lost one line of this phase — an opaque colour with
`globalAlpha` over a translucent one read one channel low — and it was lost
neither to a browser quirk nor to the redraw instability. It was lost to a
**model that had collapsed three numbers into one**.

A browser's source alpha is not one number. It is at least three:

* the colour's own alpha, which becomes a byte because it is part of the colour;
* `globalAlpha`, which stays exact and scales the already-premultiplied source;
* the pixel's coverage, which is not a scale on the source at all but a lerp
  between the destination and the whole blend.

Folding all three into one rounded byte is exact often enough to look right:
it passed 132 of 284 two-layer pairs before this phase and 66 of 96
`globalAlpha` composites after the first round. The loss is one channel on a
half-step, and the way to see it is to vary one of the three while holding the
other two still — `globalAlpha = 0.75` is the case where `50 × 0.75 = 37.5` and
`50 × 191/255 = 37.45` fall on opposite sides of a rounding.

So the finding has a second half, and it is the more useful half: **when a rule
is measured, measure it one number at a time.** The first round compared colours
and alphas and never varied `globalAlpha` against them, which is why a model
that treated the three as one could pass 70 of 70 and still be wrong. The same
shape of mistake as the redraw — fitting several things at once against a
reference that was only being asked one kind of question.

The clip took a fourth idea and not a fifth: a clip is applied to the source
before it is blended, so it is folded into the source alpha, and it is *not* a
lerp. Suite 620 pins that from its own side, and it aborted when the coverage
lerp was first applied to it — the engine's own tests caught a wrong
generalisation before the reference had to.

## Still open, named rather than implied

* Chromium's redraw instability is not modelled, deliberately. Any future
  canvas differential must use a fresh canvas per case, or it will be measuring
  which draw it read. The finding and the phase both say so.
* The other blend modes — `multiply`, `screen`, `overlay` and the rest — are
  still straight-alpha. They were not measured here, and the same recasting is
  likely to be right for them. That is a task, not a note, because "likely" is
  what this phase just demonstrated is not good enough.
