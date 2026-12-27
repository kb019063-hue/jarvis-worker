# Finding 1441 — the alpha was not a name the container knew

## What was wrong

The container already held every fact it needed. It parsed `auxC` (and could
have compared its URN), it parsed `iref` (and could have walked its
`auxl` entries), it parsed `iinf` down to each item's type — and then it
threw all three answers away and handed back the primary item alone. The
alpha was never invisible; it was *unconnected*. A decoder that reads boxes
but not relationships answers the question "what does this file contain"
correctly and the question "what does this file mean" wrongly, and the
second is the one the pixels care about. An AVIF's alpha is defined by two
facts joined together — an item whose `auxC` names an alpha URN, referenced
`auxl`-from toward the primary — and neither fact alone is the alpha: a
`thmb` item also carries an `auxC`, and an `auxl` edge without the URN is a
thumbnail edge. The fix was not a new box reader; it was one pass that joins
the facts the reader already produced.

## What changed

`AvifContainer::parse` now walks the `iref` entries it already parsed, joins
each `auxl` source to the item whose `auxC` it already read, and names the
first alpha it finds. Two lessons travelled with the change:

**Where two honest decoders disagree, the fixture must agree with both or
say so.** Building the fixtures forced the point three times. The engine's
trailing-bit check (a recorded defect, `Av1EntropyDecoder::finish()`)
refuses streams dav1d accepts; ImageMagick's delegate answers opaque alpha
and is no reference; and the engine's 4:2:0 chroma reconstruction drifts
from libheif's by up to 33 per channel on steep synthetic gradients while
agreeing to 2–6 on gentle ones of the same shapes. A fixture generated
naively would either fail the oracle or — worse — pass it by tuning the
tolerance around a divergence. The generator instead picks content where
honest decoders agree (gentle colour, hard edges only in monochrome alpha),
splices the one encoder whose streams both read, and records in the corpus
exactly who made what, so the next reader does not mistake the splice for
either encoder's native answer.

**A fixture generator is part of the contract it feeds.** The generator
asserts the properties the oracle will later assume — that the splice left
the alpha item byte-identical, that the colour stream really is the primary
item's payload, that the alpha `ispe` equals the primary's — and refuses to
write a corpus entry when any fails. The corpus's `_made_by` note says the
containers are libavif's and the colour streams ImageMagick's, because a
fixture whose provenance is a mystery is a fixture nobody may regenerate.
