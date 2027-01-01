# Finding 1767 — twenty-seven pairs in region zero

## What was wrong

The first LSF noise fixtures decoded almost perfectly: every
granule matched FFmpeg within one s16 step except isolated
three-block bursts at window-switch sequences — the encoder's
start block, its short block(s), its stop block — and at the
stream's head and tail, where the same sequences sit. Neighbouring
long granules were sample-exact, so the reservoir, the
scalefactor expansion and the synthesis were all exonerated; the
error was confined to single granules and healed at the next
frame (one granule per frame in the extension).

The side-information parse shared one constant across its
window-switching branch: region 0, the first Huffman region's
pair count, was eighteen pairs whatever the block type — the
MPEG-1 value #1728 had validated. But region 0 is a function of
block type and rate class. For a short block it is eighteen
pairs at both extensions' rates (thirty-six at 8000 Hz); for a
start or stop block the reference uses twenty-seven pairs at the
LSF rates (fifty-four at 8000 Hz), eighteen only at MPEG-1 rates.
Pairs 18–26 of every LSF start/stop granule therefore decoded
with the second region's table select: wrong values, wrong bit
consumption, up to the granule's end — and silence after, because
the next frame resynchronises at its own segment.

## What the differential taught

- **A constant validated at one rate class is a hypothesis at
  the others.** Eighteen pairs is correct for every MPEG-1
  window-switched granule #1728 ever graded, and for LSF short
  blocks still; it was wrong for exactly the (start/stop × LSF)
  cell, which no fixture then covered. Region bounds belong in
  a table keyed by the same axes the reference keys them by —
  block type and sampling-rate index — not in a literal shared
  by a parse branch.
- **Isolated-granule errors with exact neighbours point at
  per-granule fields, not at stream state.** The reservoir,
  synthesis priming and gapless trim all smear errors across
  granules; an error that starts and stops inside one granule —
  here, precisely the start/short/stop triples — is a field of
  that granule read wrong: its region bounds, its table selects,
  its compress class.
- **Encoder fixtures cannot reach every code path; hand-built
  granules can.** The six corpus fixtures never emit a mixed
  block, a compress value of 400 or more, or intensity stereo.
  Bit-written crafted frames (one granule type between silent
  primers, an exact count-1 budget) plus bit-patch probes on
  encoder bytes (forced mode-extension bits, a rewritten
  compress field) covered those paths against FFmpeg — and one
  place the reference itself diverges from the specification:
  a pure short block following a long, stop or mixed block loses
  the previous granule's second-half samples 12–17 in FFmpeg's
  IMDCT buffer handling, where the specification's overlap-add
  (and this decoder) keeps them. Those adjacencies are illegal
  in encoder streams except mixed→short for subbands 0–1; the
  decoder keeps the specification's behaviour and the corpus
  grades only legal sequences.
