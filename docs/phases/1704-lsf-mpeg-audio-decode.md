# Phase 1704 — the low-sampling-frequency extension decodes

Agent: Guillemot. Finding 1704. Roadmap: **Tier 2 row 36, Media** —
the low-sampling-frequency extension's tables, recorded as its own
piece by #1567 (its header and finding name the refusal) and still
listed open in the audio/video task file. The MP3 demuxer already
walked MPEG-2 and MPEG-2.5 frames with their tables (#1537); the
Layers I/II decoder refused every non-MPEG-1 stream. This piece
drops that refusal. Layer III stays refused — its own piece, in
both extensions. Base `ffb8c8f1…`.

## What was wrong

After Phase 1567 the engine decoded MPEG-1 Layers I and II to PCM
and refused the extension's streams whole: `decode_mpeg_audio_layers_1_2`
returned Unsupported for any stream whose version was not MPEG-1,
"the low-sampling-frequency extension's tables are its own piece" —
even though the demux half had located those frames' spans with the
extension's tables for a year of phases.

## Contract and implementation

**The decoder's header reading** (`read_mpeg_frame_header`) learns
the extension's tables, folded as `Mp3Container` folds them:
MPEG-1 alone in one bitrate group; MPEG-2 and MPEG-2.5 sharing the
lower bitrate table; sample rates halved (22050/24000/16000) and
quartered (11025/12000/8000). The reserved version (bits `01`)
stays refused. The header records `lsf` for the one place the
extension changes the decoding itself:

**Layer II's allocation table.** The extension does not pick among
MPEG-1's four tables by rate and bitrate — it has a fifth of its
own, selected for every MPEG-2/2.5 stream whatever its rate and
bitrate (ISO/IEC 13818-3 §2.4.3.2's rule, as FFmpeg's
`ff_mpa_l2_select_table` states it): thirty subbands, bands 0–3
the full 4-bit classes, 4–10 the 3-bit classes, 11–29 only the
grouped classes. `kLayer2Alloc4` carries it in the engine's class
shape, converted entry by entry from the reference's packed form
and checked against the four tables already in the tree (the
conversion of the MPEG-1 table reproduces `kLayer2Alloc0` band for
band). Layer I needs no new table: its allocations ride in the
stream and its subbands are always thirty-two.

**The refusal goes.** `decode_mpeg_audio_layers_1_2` no longer
refuses non-MPEG-1 versions; Layer III's refusal is unchanged.

**The fixtures** (generator's mp3 family, its own manifest): an
ffmpeg-encoded MPEG-2 Layer II at 22.05 kHz mono and at 24 kHz
stereo, a hand-built MPEG-2 Layer I at 22.05 kHz, and a hand-built
MPEG-2.5 Layer II at 11.025 kHz through the fifth table — each
with its decode graded against ffmpeg's own decode under the
recorded one-s16-step bound. (FFmpeg's mp2 encoder refuses the
MPEG-2.5 rates, so 2.5 is graded from hand-built frames; ffmpeg
decodes them all the same.) The verifier's decode arm gains the
per-channel reading of `pcm_frames` its stereo case needed
(finding 1704).

## Tests

`tests/suites/1704-lsf-mpeg-audio-decode.cpp` — one test, the two
hand-built streams embedded as hex: the MPEG-2 Layer I walk at
22050 Hz and the MPEG-2.5 Layer II stream at 11025 Hz through the
fifth allocation table, each to planar float PCM with its frame
and sample counts.

## Verification

- `make verify-media-webgl-codecs` (PyAV wheel): 25/25 corpus
  cases, 5/5 negative controls, **demux 565/565** — the four LSF
  fixtures' decodes within one s16 step of ffmpeg's own decode,
  the MPEG-1 fixtures unchanged; fuzz crash-free.
- Suites 1704, 1567 and 1537 pass in-engine.
- `tools/ci/check_docs.py --base origin/main`: 0 failures.
  `tools/ci/check_suites.py`: ok.
