# Finding 956 — the reference that changed its mind

Status: **closed by Phase 956**. Two translucent canvas layers were up to six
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

## Still open, named rather than implied

* Chromium's redraw instability is not modelled, deliberately. Any future
  canvas differential must use a fresh canvas per case, or it will be measuring
  which draw it read. The finding and the phase both say so.
* The other blend modes — `multiply`, `screen`, `overlay` and the rest — are
  still straight-alpha. They were not measured here, and the same recasting is
  likely to be right for them. That is a task, not a note, because "likely" is
  what this phase just demonstrated is not good enough.
