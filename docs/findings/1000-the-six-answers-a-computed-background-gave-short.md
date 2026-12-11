# Finding 1000 — the six answers a computed `background` gave short

Status: **closed**. Phase 1000
(`docs/phases/1000-a-computed-background-composes-every-longhand.md`) closed it,
and the probe that found it says so in a number.

## The measurement

`tools/computed/background_override_probe.py` asks 15 stylesheet cases of the
computed `background` and of its eight longhands, in three engines: jsdom 31,
Chromium 158, and this one.

```
before   six of fifteen cases differed from Chromium (5, 6, 8, 10, 12, 14)
after    none do
```

The six were the same defect wearing six faces: the shorthand was answered from
the *stored text* when it could be, and from the colour alone when it could not.

| case | written | Chromium | this engine, before |
| :--- | :--- | :--- | :--- |
| 5 | `background: linear-gradient(red, blue) yellow; background-color: green` | the gradient, its colours computed | `rgb(0, 128, 0)` |
| 6 | `background: url(x.png), url(y.png) red; background-color: blue` | two layers, colour on the last | `rgb(0, 0, 255)` |
| 8 | `background: red; background-color: blue` | `rgb(0, 0, 255) none repeat scroll …` | `rgb(0, 0, 255)` |
| 10 | `… no-repeat center url(x.png) red; background-color: blue !important` | `50% 50%`, the keyword computed | the colour alone |
| 12 | `background: url(x.png) red; background-color: currentcolor; color: green` | `rgb(0, 128, 0) url("x.png") …` | the colour alone |
| 14 | `background: url(x.png) red; background-color: blue; background-image: none` | `none` in the layer | the colour alone |

## What the fix is, in four sentences

A `background`'s expansion now writes one entry per comma-separated layer for each
list-valued longhand, with the colour — which the grammar allows only on the
bottom layer — on the last, so a multi-layer declaration has longhands at all;
`resolved()` gained branches for `background-image` (a gradient's colours are
computed colours) and `background-position` (keywords compute to percentages, per
axis); `computed_background()` composes the eight computed longhands into
Chromium's `colour image repeat attachment position / size origin clip` per layer;
and the two old fallbacks — the stored text and the colour-alone answer — were
deleted rather than kept beside the new path.

## The defect this nearly shipped

The first `background-position` branch treated `left`/`right` and `top`/`bottom`
as interchangeable ends of one axis, so a lone `bottom` read `100% 50%` where
Chromium reads `50% 100%`. The reftest corpus does not paint a computed
`background-position`, and the suite written first did not ask for a lone
vertical keyword; the probe did, on a case added for exactly this reason. The axis
a keyword belongs to is the rule, and a `center` beside a vertical keyword is the
other axis, not "the second one".

## The probe had to move with Phase 963

Phase 963 made a computed `url()` the absolute address it resolves to, and the
probe as it stood read eleven differences that were only the page's address: the
engine read the page at `file:///tmp/...`, Chromium had the relative `x.png` of a
`setContent` page. The probe now serves the engine the page from a local socket
and puts a `<base>` on every case, so all three engines resolve the same relative
address and the comparison is about the shorthand again. That is a change to the
instrument, not to the rule, and it is why the count below is 15 of 15 and not
the six of the original run.

## What it leaves

Two things the task named are still open, and neither is in this probe's cases:
`var()` in a `background` and a CSS-wide keyword that inherits a whole shorthand
(`background: inherit`) resolve through the longhand machinery and are answered
per longhand, not as the shorthand's own computed value. The reftest corpus's
`css-backgrounds` disagreements are painted-layer differences — `space`/`round`
tiling, gradient repaint — and are not affected by this work: the corpus is
unchanged at 362 agreeing of 502.

## The send-back found the complement: three answers too many

A layered `background` cut to one image by a later `setProperty` was answered
with the *stored* list lengths, so every list read two entries where the browser
reads one, and the image read `none, none` where it reads `none`. The cause was
the same collapse that makes the attribute readable: it wrote a layer for every
list entry, image or no image, and a shorthand with more layers than images
re-parses as one invented `none` per layer -- the reverse of the six short
answers this finding is about, and from the same seam. A collapse now has to
read back as the longhands it came from, or it does not happen.

The measure that separates the two: on the 600-case board, answers the base got
right and this phase gets wrong stood at 17 on the first head and at 0 after the
mend; answers the base got wrong and this phase gets right went from 780 to 873.
