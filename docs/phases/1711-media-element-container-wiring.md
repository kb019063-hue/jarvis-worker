# Phase 1711 — the media element answers for the demuxed containers

Agent: Corncrake. Finding 1711. Roadmap: **Tier 2 row 36, Media** — the
HTMLMediaElement wiring the audio/video task file has named open since
the MP4 and Ogg demux landed in #1464: the element loaded only WAV
data URLs, and every other container the row's demuxers parse answered
as if the bytes were unsupported. Base `ffb8c8f1…`.

## What was wrong

`media_sync_source` handed a data URL to `decode_wav_data_uri` and, on
failure, answered `MEDIA_ERR_SRC_NOT_SUPPORTED` with the WAV decode
error. An MP4, Ogg, WebM, MP3, MPEG-TS or MPEG-PS data URL — every one
of them bytes the engine demuxes well — got the same answer, so the
element knew nothing about the containers the engine had carried since
#1464, and `play()` on a refused file resolved instead of rejecting.

## Contract and implementation

**The load path** sniffs the container the way the demuxers do — `RIFF`
plus `WAVE`, `OggS`, the EBML header, `ftyp` at offset 4, an ID3 tag or
a frame sync, the TS sync byte, a pack header — and hands the bytes to
the landed parser, whose status decides the answer:

- **Ok and decodable** — WAV PCM; an MP4 whose audio tracks are all PCM
  (`is_pcm()`, no video track); MPEG audio layers I and II and MPEG-1
  layer III (the decoder #1728 landed); a TS or PS whose audio is MPEG
  audio and whose PES payload parses as a decodable layer — loads
  metadata: `HAVE_ENOUGH_DATA`, `NETWORK_IDLE`, a finite
  duration, `buffered` `[0, duration]`, `currentSrc` set, no error.
  The duration is the container's own arithmetic: an MP4's
  `duration_in_timescale` over the track `timescale`; the MP3
  demuxer's frames-times-samples `duration_ns`; the TS/PS audio
  track's PES PTS span over the 90 kHz clock.
- **Ok and refused** — every Ogg codec; every WebM codec; an MP4 audio
  track that is not PCM (named by its `stsd` fourcc); an MP4 video
  track; the low-sampling-frequency extension's MPEG audio layer III
  (MPEG-2/2.5 — MPEG-1 layer III decodes since #1728 and loads); a TS
  or PS track the stream_type table or the PSM names a refused codec
  for — answers the resource-selection failure the HTML specification
  answers for codecs the user agent cannot decode:
  `MEDIA_ERR_SRC_NOT_SUPPORTED` with the codec's recorded refusal
  reason, `HAVE_NOTHING`, `NETWORK_NO_SOURCE`, NaN duration, empty
  `currentSrc` — so `play()` rejects `NotSupportedError` instead of
  resolving into silence.
- **Not Ok / no sniffer** — the parser's error, or "unrecognized media
  container", in the same failure shape.

The element still decodes nothing here: decodability is the codec's
identity, the same identity `decode_pcm_track` and
`decode_mpeg_audio_layers_1_2` answer to, and the refusal reasons are
the recorded ones those entry points give. The stale `canPlayType`
comment (no demux or codec stack) is mended to say what the answers
actually are; the table's answers are untouched — `maybe` stays true of
every machine, and `probably` is a claim this piece does not make.

## Fixtures

No new file lands in `tests/media/`: the wiring fixtures are the
committed ones whose provenance the manifests already record
(`ipcm16_8000.mp4`, `layer2_hand.mp3`) plus ten built in memory by the
same generator's builders (`mp4_pcm_file`-style boxes, `ogg_packet_stream`,
`minimal_webm`, `TsBuilder`, `pack_mpeg2_ps`/`system_header_ps`/`psm_ps`/
`pes_mpeg2_ps`, `hand_l2_stream`) and embedded inline — base64 in the
corpus cases, hex in the suite. `media_check --probe-media` verified
each of the twelve before a case was written: the mp4a entry reads
`mp4a`, the avc1 entry `avc1`, the L3 headers read MPEG-1 layer 3 at
44100 Hz, the TS/PS samples' payloads parse as layer 2.

## Tests

`tests/conformance/media_webgl_codecs.json` gains thirteen `audio_video`
cases: one load per container family that decodes (MP4 PCM, MP3 layer
II, MPEG-1 layer III — the decoder #1728 landed, the element loads it —
TS MPEG audio at PTS span 1 s, PS MPEG audio likewise), one refusal per
family with the codec's reason named and asserted (MP4 mp4a, MP4 avc1,
the extension's layer III — whose `play()` also rejects
`NotSupportedError` — Ogg vorbis, Ogg opus, WebM opus, TS AAC,
unrecognized bytes), each pinning
`readyState`/`networkState`/duration-`NaN`/error code/reason
needle/`currentSrc`/`buffered` together.

`tests/suites/1711-media-element-container-wiring.cpp` — one test, the
same thirteen fixtures embedded as hex: the demuxers' own facts the
wiring leans on (the extension's L3 stream is MPEG-2.5 layer 3 at
11025 Hz, the MPEG-1 L3 stream four 1152-sample frames at 44100 Hz,
the TS track is 0x03 with PTS 0 and 90000), then the element's
thirteen answers per container through the same data URLs, with the
WAV path's landed answer pinned unchanged.

## Verification

- `make verify-media-webgl-codecs`: **38/38 corpus** (25 `audio_video`,
  was 12), 5/5 negative controls, **demux 548/548** (the merged tree's
  own fixtures, #1704's and #1728's included), fuzz crash-free.
- `make suite SUITE=tests/suites/1711-…`: the suite passes in-engine,
  alone. The whole suites' binary is killed by this sandbox's memory
  ceiling (rc 137, `Killed`) — the known local ceiling, noted honestly;
  CI runs every suite and is the arbiter.
- `tools/ci/check_docs.py --base origin/main`: 0 failures.
- `check_suites.py`, `check_numbers.py`, `check_srcs.py`: ok.
- The wiring integrates #1728, which landed while this piece was in
  review: MPEG-1 layer III loads through the same identity, the
  extension's layer III refusal is the reason the decoder records,
  and the corpus gains the MPEG-1-L3-loads case beside the
  extension-refuses one.
