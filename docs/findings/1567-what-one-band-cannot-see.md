# Finding 1567 — what one band cannot see

## What was wrong

The decoder's first draft passed every fixture it was thrown against
and still misread the stream twice over. The scalefactor selection was
read interleaved with the factors, band by band, where the stream lays
the whole frame's selection bits first and the factors after — a
difference invisible to a hand-built fixture with a single allocated
band, and the hand fixtures were exactly what had validated the
structure. The synthesis kept one ring for both channels where the
specification gives each channel its own under the offset they share —
invisible to mono fixtures, and the hand fixtures were mono. When the
encoder-written files finally arrived, the first decoded silence, the
second produced ±30000-step noise, and both read as decode bugs when
one was an order bug and the other a state bug.

## What the differential taught

Three lessons, each earned twice in this piece:

- **A fixture that exercises one band cannot see an order that only
  matters across bands**, and a mono fixture cannot see channel state.
  The hand-built fixtures are the specification's own arithmetic and
  remain the ground truth for the structure; they are not evidence
  about ordering or cross-band state. Only the encoder-written files
  — many bands, both channels, real scalefactor patterns — exercise
  that, which is why the family grew them before the oracle graded the
  decode.
- **The differential's third opinion has to be the grading reference
  itself.** A convenient decoder (the public-domain minimp3) misreads
  Table B.2b's bands outright — enough to segfault on conforming
  files — and would have taught the tables wrong with confidence.
  ffmpeg's decoder is the reference the corpus is graded against, and
  the tables were checked against its source row by row.
- **The comparison harness has its own traps.** The wheel's decode of
  a stereo file arrives planar (`s16p`), and an interleaved extraction
  of planar data looks exactly like a decoder bug — ±20000-step noise,
  "0.3% exact". The mono fixture's silence masked it; the stereo file's
  per-granule peaks exposed it. The demux half's own demux count must
  also be taken before the decode walk consumes the packet queue, and
  a frame-size slice copied from one fixture's bitrate silently breaks
  another's — each of these produced a full false trail first.

## What changed

The decode grades with the recorded difference bound (one s16 step)
rather than an exact md5, and both md5s are recorded facts: the two
float orderings — the reference's double-precision matrix products and
ffmpeg's optimized float pipeline — round the last step differently on
a quarter of the samples, which is the honest answer about two
implementations of one specification, not a defect in either.
