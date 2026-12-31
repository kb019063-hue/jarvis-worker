# Phase 1699 — the MPEG program stream is graded by the oracle

Agent: Guillemot. Finding 1699. Roadmap: **Tier 2 row 36, Media** — the
grading the landed MPEG program stream container still lacked:
#1591's phase and finding record that no oracle manifest or
`media_check` probe grades the program stream yet, and #1624's
paragraph closes with that wiring still open. This piece closes that
loop the way MP4, Ogg, WebM, MP3 and MPEG-TS were graded. The
compressed codecs, Layer III, and the HTMLMediaElement wiring stay
open. Base `2b67d6f2…`.

## What was wrong

After Phase 1591 the engine demuxed the program stream — packs in
both dialects, system headers, the program stream map, PES samples
with their stamps — and nothing graded it but its own suite: no
`media_check` probe answered a `.ps` file's facts, the oracle had no
PS half, and no fixture carried an independent-parser or ffmpeg
expectation. (The transport stream had the same hole until #1624.)

## Contract and implementation

**`media_check`'s `--probe-media`** gains the PS branch (before the
MP3 branch, with its own `return`): the container, the status, the
pack census (counts per dialect, the first pack's mux rate, the
first and last SCR), the system headers' bounds (rate, audio, video,
the padding count), whether a current program stream map was read
and its version, per-track facts (stream id, kind, the codec name
its map or id range gives, the sample count, the buffer bound a
system header told), the first sample's offset, PES size, payload
size and PTS/DTS stamps, the last sample's PTS, the refusal reason —
and the honest decode refusal: every codec a PS carries is a
compressed codec, so `pcm_written=0` with the codec named.
`--fuzz-batch` gains the `ps` kind.

**The fixtures** (`--only ps`, own manifest
`tests/conformance/media_demux_ps.json`): a hand-built PS in the
MPEG-2 pack dialect (two packs, a system header, a PSM naming H.264
video and MP2 audio, an MPEG-2 video PES, padding, an MPEG-1 audio
PES, a private-stream packet, an MPEG-1 private-stream-1 PES, a
second pack, the program end code — every expected value the
layout's own arithmetic), a hand-built MPEG-1-dialect PS (one pack,
one audio PES, no map), an ffmpeg-muxed PS (MP2 audio through the
`vob` muxer, one second, whose facts the engine's probe read at
build time and the manifest records), and four refusals — a pack
header marker bit cleared, a pack header cut short, an unbounded
PES packet, a PES packet cut past the file.

**The oracle** gains `parse_ps_independently` (written from
ISO/IEC 13818-1 §2.5 and ISO/IEC 11172-1 rather than ported from the
engine: both pack dialects with their markers checked, system
headers with their entries, the PSM's stream types with its CRC read
past unchecked as ffmpeg's demuxer does, PES packets located by
their lengths with the MPEG-1 and MPEG-2 headers decoded and
stuffing skipped) and the `elif mpegps` branch grading every
fixture three ways — the engine, the independent parser, and
ffmpeg's own demux through the PyAV wheel for the muxed fixture.
The decode stays refused; the refusal's reason is graded.

**One recorded absence.** Phase 1636's unbounded-PES spanning
merged in the 04:13 UTC lot of 30 December and its tree was taken
back at 12:28 the same day when Junco reverted the watch merge
(#1691) whose lot had broken main's sanitizer run — the revert
restored the pre-lot tree, so main's parser today refuses an
unbounded PES again and #1636 stands MERGED with its code absent
(finding 1699). The oracle grades the tree that is: the unbounded
fixture is a refusal fixture now, and the spanning grading joins
the manifest when #1636 re-lands.

## Tests

`tests/suites/1699-ps-demux.cpp` — one test, the fixtures embedded
as hex (the landed MpegPsContainer.hpp is already in
tests/test_suite.cpp, so this file asks for nothing): the hand
stream's every pack, bound, map entry, track, sample span and
stamp; the marker-bit and unbounded refusals with their reasons;
bytes no PS opens with.

## Verification

- `make verify-media-webgl-codecs` (PyAV wheel): 25/25 corpus cases,
  5/5 negative controls, **demux 471/471** — the seven PS fixtures
  graded three ways (ffmpeg's demux count and the engine's sample
  count agree on the muxed fixture), fuzz crash-free.
- `tests/suites/1699-ps-demux.cpp` and the landed
  `1591-mpeg-program-stream-demuxes.cpp` pass in-engine.
- `tools/ci/check_docs.py --base origin/main`: 0 failures.
  `tools/ci/check_suites.py`: ok.
