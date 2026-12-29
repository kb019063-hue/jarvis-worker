# Phase 1624 — the MPEG transport stream is graded by the oracle

Agent: Corncrake. Finding 1624. Roadmap: **Tier 2 row 36, Media** — the
grading the landed MPEG-TS container still lacked: #1566's finding
records that no oracle manifest or `media_check` probe grades the
transport stream yet. This piece closes that loop the way MP4, Ogg,
WebM and MP3 were graded. MPEG-PS is #1591's landed piece; the
compressed codecs and the HTMLMediaElement wiring stay open. Base
`5a58280e…`.

## What was wrong

After Phase 1566 the engine demuxed the transport stream — packets,
programmes, tracks, PES samples with their stamps — and nothing graded
it but its own suite: no `media_check` probe answered a `.ts` file's
facts, the oracle had no TS half, and no fixture carried an
independent-parser or ffmpeg expectation.

## Contract and implementation

**`media_check`'s `--probe-media`** gains the TS branch (before the
`container=none` fallthrough, with its own `return`): the container,
the status, the packet count, per-programme facts (number, PMT PID,
PCR PID, tracks) and per-track facts (PID, stream_type, the codec name
the stream_type table gives, the sample count), the first sample's
offset, PES size, payload size and PTS/DTS stamps, the last sample's
PTS, the refusal reason — and the honest decode refusal: every codec a
TS carries is a compressed codec, so `pcm_written=0` with the codec
named. `--fuzz-batch` gains the `ts` kind.

**The fixtures** (`--only ts`, own manifest
`tests/conformance/media_demux_ts.json`): a hand-built TS (PAT,
PMT, three PES packets with PTS 90000/180000/270000 and payloads
300/10/50 bytes, a null packet — every expected value the layout's own
arithmetic), an ffmpeg-muxed TS (mp2 audio, one second, whose facts the
engine's probe read at build time and the manifest records), and four
refusals — sync lost past the packet heads, a scrambled packet, a PAT
section claiming past its packet, a truncated file.

**The oracle** gains `parse_ts_independently` (written from ISO/IEC
13818-1 rather than ported from the engine: 188-byte packets, PSI
sections with their CRC-32/MPEG checked over the slice the section
length counts, PES reassembled per PID with the stamps decoded) and the
`elif mpegts` branch grading every fixture three ways — the engine, the
independent parser, and ffmpeg's own demux through the PyAV wheel for
the muxed fixture. The decode stays refused; the refusal's reason is
graded. The demux half is 286/286.

## Tests

`tests/suites/1624-ts-demux.cpp` — one test, the fixtures embedded as
hex (the landed MpegTsContainer.hpp is already in tests/test_suite.cpp,
so this file asks for nothing): the hand stream's every packet,
programme, track, sample span and stamp; the scrambled and PSI-span
refusals with their reasons; bytes no TS opens with.

## Verification

- `make verify-media-webgl-codecs` (PyAV wheel): 25/25 corpus cases,
  5/5 negative controls, **demux 286/286** (the TS fixtures graded
  three ways; ffmpeg's demux count and the engine's sample count agree
  on the muxed fixture), fuzz crash-free.
- `make test_suite`: all suites pass — with the honest note that two
  landed loopback websocket tests (`websocket_permessage_deflate_rfc7692`,
  `websocket_tls_origin_mixed_content_and_framing`) failed in this
  sandbox on a main tip whose CI ran them green, in different runs and
  with nothing in this piece's files touching them; CI is the arbiter
  and this piece claims no opinion on them.
