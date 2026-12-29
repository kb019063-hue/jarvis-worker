# Phase 1537 — the MP3 container demuxes to frames and durations

Agent: Corncrake. Finding 1537. Roadmap: **Tier 2 row 36, Media** — the
"streaming container demux" last piece of the task file's open list
(MP4/WebM/Ogg/MP3), taken as MP3: the MPEG audio stream as its own
container (ISO/IEC 11172-3 for MPEG-1, 13818-3 for MPEG-2, the 2.5
extension by convention, plus the ID3v2 tag specification). MP4 and Ogg
landed in Phase 1464, WebM in Phase 1505; the MPEG program and transport
streams (PS/TS) are the container work still open, with the codecs
themselves open behind them. Base `0998aa3a…`.

## What was wrong

After Phase 1505 the engine demuxed MP4, Ogg and WebM, and MP3 — the
format most audio on the web still arrives in — answered nothing: no
frame walk, no durations, no Xing counts, and `media_check` could not
say anything about an `.mp3` file. The media oracle's demux half had no
MP3 half.

## Contract and implementation

**`Mp3Container`** (`src/render/Mp3Container.cpp`): the ID3v2 preamble
skipped by its syncsafe size (versions 2.2, 2.3 and 2.4 named; a tag
whose size runs past the file is **Malformed**), and the MPEG audio
frame layer — the eleven sync bits, the version and layer fields (the
reserved entries refused, MPEG-2.5 read through its own version code),
the protection bit and the CRC it announces, the bitrate and samplerate
tables per version group (free-format bitrate **Unsupported**, the bad
bitrate entry and the reserved samplerate **Malformed**), the channel
mode from the fourth header byte, and the frame length arithmetic per
layer — Layer I in 4-byte slots with its own coefficient, Layers II and
III whole bytes, padding included. Every frame is located, counted and
sample-accurately timestamped (the frame's sample index over its
header's samplerate); the whole stream's duration is the frames' own
arithmetic, not an estimate. A stream whose headers disagree about
version, layer, samplerate or channel count is **Malformed**, and once
the frame table has started, a sync that fails its tables is a broken
frame — refused with the same reasons, not slid past as noise (noise
before the first frame is slid past, and the refusal rules name the
first frame's own tables too). The Xing/Info header in the first frame
and Fraunhofer's VBRI are read for their own counts, which the manifest
records as the muxer's facts, distinct from the file's. Every layer
(I, II, III) MPEG audio carries is a compressed codec and stays
**refused at decode with its recorded reason** — this piece locates and
counts and refuses; the decode arrives with the codecs themselves.
`media_check`'s `--probe-media` answers MP3's facts (container, status,
version, layer, bitrate, rate, channels, mode, samples per frame,
frames, duration, Xing/VBRI counts, the first and last frames' spans
and the second frame's size and sample index, the refusal reason, and
the honest `pcm_written=0` with the codec named) and `--fuzz-batch`
gains the `mp3` kind.

The MP3 fixtures live in their own manifest,
`tests/conformance/media_demux_mp3.json` — written by
`tools/conformance/make_media_demux_fixtures.py --only mp3` (the
families delete and rebuild their own directories; nothing is
overwritten) — because `tests/conformance/media_webgl_codecs.json` is
another open pull request's claimed file. The oracle reads both
manifests in one pass. Eight fixtures: two ffmpeg-muxed (libmp3lame CBR
128 kbps mono and VBR qscale 4 stereo, one second each at 44.1 kHz),
one hand-built (an ID3v2.4 preamble, ten frames by the tables with a
Xing header, every expected value the specification's own arithmetic),
and five refusals — the free-format bitrate, the reserved samplerate,
an ID3 tag that lies about its size, a file cut inside the last frame's
declared span, and bytes that are not MPEG audio at all. Each Ok
fixture is graded against the engine, an independent spec walk
(`parse_mp3_independently`, written from the tables rather than ported
from the engine), and ffmpeg's own demux through the PyAV wheel; the
refusals are graded against their reasons. The demux half is 153/153.

## Tests

`tests/suites/1537-the-mp3-container-demuxes-to-frames-and-durations.cpp`
— one test, the fixtures embedded as hex (the unit suites read no
files): the three-frame Xing stream's every span and sample index, the
padding's byte, the Xing counts, the duration's exact integer
arithmetic, and the refusals — a frame that runs past the file, the
free-format bitrate, the reserved samplerate, the lying ID3 tag, and
bytes with no sync at all.

## Verification

- `make verify-media-webgl-codecs` (PyAV wheel): 25/25 corpus cases,
  5/5 negative controls, **demux 153/153**, fuzz (200 mutations across
  every Ok fixture of every family) crash-free.
- `make test_suite`: all 1320 suites pass, this one included.
- Honest limits, recorded rather than hidden: the decode refusal is the
  probe's own words; the Xing count is graded as the muxer's fact, not
  the file's (finding 1537); CI's Python has no PyAV, so the oracle's
  PyAV differential answers here and in the artifact log, and CI green
  means the engine, the independent parser and the manifest agree.
