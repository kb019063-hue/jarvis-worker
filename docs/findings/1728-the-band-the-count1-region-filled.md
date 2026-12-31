# Finding 1728 — the band the count-1 region filled

## What was wrong

Two quiet granules exposed the same assumption from two sides.
The decoder tracked each granule's highest touched band
(`maxband`) from its big-values pairs, and keyed three things to
it: alias reduction stopped below it, the mid/side unmix stopped
at it, and the intensity boundary started at it. For a loud
granule that is exact — big-values reach the top band and
`maxband` is 32 whatever the count-1 region did. For the first
granule of a stream (an encoder's ramp-up: big_values 16 and 12,
the rest of the spectrum filled by count-1 quads) `maxband` read
3 while nonzero samples ran to subband 22, and two errors
followed:

- Mid/side unmixing stopped at subband 3, leaving the
  count-1-filled bands above it un-unmixed — the right channel
  read the mid signal, the left read it straight. The PCM error
  was 0.005 at the stream head and decayed over the synthesis
  window, then vanished: every later granule's big-values covered
  the spectrum the count-1 region had filled.
- Alias reduction, limited to `maxband − 1` pairs, skipped the
  pair at the boundary. That pair still matters when the upper
  band is zero: the butterfly scales the nonzero band below it
  (`bu·cs`). FFmpeg and the reference decoder run all 31 pairs
  for long blocks regardless of the touched-band count, so the
  first granule's samples were off by up to 1.3e-4 — and the last
  granule of a stream, quiet again, was off the same way at the
  tail.

## What the differential taught

- **`maxband` must be written by every nonzero sample, count-1
  included.** The reference tracks it in both dequantization
  loops; tracking it only in the big-values loop made the
  boundary a statement about the encoder's region split, not
  about the signal. A quad that the rewind rule drops must not
  raise the boundary either — the updates commit only when the
  quad is accepted.
- **A limit that only binds on quiet granules is invisible to
  every loud fixture.** Steady-state granules cannot see either
  bug: at full spectrum both limits coincide with the correct
  behaviour. The witnesses were the stream's first granule
  (encoder ramp-up, small big_values) and its last (padding) —
  the same places gapless trimming already made us measure
  carefully. Differential testing against FFmpeg at the head and
  tail, not just in the body, is what found them; per-granule
  xr dumps against the reference decoder then localized both
  inside one function each.
- **The synthesis was never wrong.** With the hybrid blocks
  dumped, FFmpeg's own synth filter (compiled from its source)
  fed with this decoder's blocks reproduced this decoder's PCM
  sample for sample. Localizing by stage — xr, then hybrid,
  then synthesis — turned a 0.005 head error with a decaying
  envelope into a two-line bound fix.
