# Finding 1704 — the extension has its own table

## What was wrong

The natural first draft of this piece generalized `pick_table`:
MPEG-1's Layer II decoder chooses among four allocation tables by
comparing the sample rate (48/32 kHz) and the per-channel bitrate,
so an LSF stream at 22050 Hz would fall into one of those
comparisons and pick *some* table. It would have decoded eagerly
and wrongly: for MPEG-2/2.5 there is no comparison to generalize.
ISO/IEC 13818-3 gives the extension a fifth allocation table of
its own — thirty subbands with their own class widths — selected
for every LSF stream whatever its rate and bitrate, as FFmpeg's
`ff_mpa_l2_select_table` states it in one branch:
`if (lsf) table = 4;`. At 22050 Hz and 64 kbps the generalized
comparison picks table 2 (sblimit 8); the stream was written with
table 4 (sblimit 30), so every allocation, scalefactor and sample
after the first band reads at the wrong width — garbage that
still "decodes".

## What the differential taught

- **An extension that reuses the frame syntax may still carry its
  own tables, selected by its own flag, not by the base format's
  comparisons.** The header fields generalize (bitrate, rate);
  the allocation table does not. The tell was asking what the
  four MPEG-1 tables are *for*: they exist because allocation
  density follows bandwidth at 32–48 kHz, and the extension
  answers that question once, for all its rates, with a table
  whose 22.05 kHz shape (30 subbands) is not any MPEG-1 rate's.
- **The conversion was checkable before it was used.** FFmpeg
  packs its allocation tables as bytes per band (code width, then
  a quantisation index per allocation value); the engine keeps
  classes. Converting the already-landed MPEG-1 table through the
  same rule reproduced `kLayer2Alloc0` band for band, so the LSF
  table's conversion carried its proof with it — and the decode
  differential then measured max |s16 diff| = 1, the recorded
  bound, on hand-built and encoder-written streams alike.
- **Header bits are the shared-shift trap again** (finding 1566's
  lesson, relearned at the fixture builder): the first hand-built
  LSF frames put the version bits at the wrong end of the second
  byte (0xE9, the reserved version) and the bitrate index one
  high (index 5 is 40 kbps in the LSF Layer II table, not 32).
  Builder and tree agreed with themselves; only FFmpeg's probe —
  the outside witness — refused the file outright. Constants
  that name a table entry must be pinned from the table, counted
  out loud (index 4 = 32 kbps), not remembered.
- **The first stereo decode fixture found a units split no mono
  fixture could see** (finding 1567's "a mono fixture cannot see
  channel state", in the oracle this time): `pcm_frames` meant
  per-channel frames on the engine side and total interleaved
  samples on the ffmpeg side — the same number for every fixture
  until a stereo decode was graded. The manifest now records the
  per-channel count everywhere, which for mono is the same number
  it always was.
