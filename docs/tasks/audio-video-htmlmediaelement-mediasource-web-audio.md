# Audio/Video (`HTMLMediaElement`, `MediaSource`, Web Audio), WebCodecs, and WebGL 1/2 — measured by CI oracle since Phase 229

**Audio/Video (`HTMLMediaElement`, `MediaSource`, Web Audio), WebCodecs, and WebGL 1/2 — measured by CI oracle since Phase 229** ([`docs/phases/229-media-webgl-and-codecs-oracle.md`](docs/phases/229-media-webgl-and-codecs-oracle.md), [finding 233](docs/findings/233-audio-video-webgl-and-codecs-unmeasured.md)). `make verify-media-webgl-codecs` (`tools/conformance/verify_media_webgl_codecs.py`, `tests/conformance/media_webgl_codecs.json`, wired into CI `Build & unit tests` and `asan-verify`) grades **25 normative spec checks** with **5 built-in negative controls** under the `PASS`/`KNOWN`/`FIXED`/`FAIL` contract: **25/25 pass, 0 `KNOWN`** (**`audio_video=12/12`**, **`webcodecs=5/5`**, **`webgl=8/8`**). Phase 253 ([finding 257](docs/findings/257-a-media-element-kept-nothing.md), [phase](docs/phases/253-an-honest-media-element.md)) promoted 6 `HTMLMediaElement` state/constant/range-error/`canPlayType`/`play()` cases; Phase 275 ([finding 279](docs/findings/279-webgl-contexts-and-rasterizer-were-missing.md), [phase](docs/phases/275-webgl-software-pipeline.md)) landed the CPU software WebGL 1.0/2.0 pipeline + GLSL ES 1.00/3.00 compiler/evaluator and cleared all 6 WebGL cases plus `webgl_clear_paints_canvas_green` (**65/66** in `tests/render/reftests.json`); **Phase 287** ([finding 292](docs/findings/292-media-decode-mse-web-audio-and-webcodecs-were-missing.md), [phase](docs/phases/287-media-audio-mse-and-webcodecs.md)) added the RIFF/WAVE PCM/IEEE-float decoder, `HTMLMediaElement` `data:` WAV loading (`readyState`, `duration`, `buffered`/`seekable` `TimeRanges`, `MediaError`, `play()`), W3C MSE (`MediaSource`, `SourceBuffer`, `SourceBufferList`), W3C Web Audio (`BaseAudioContext`, `AudioContext`, `OfflineAudioContext` DSP renderer, `AudioBuffer`, `decodeAudioData`, `GainNode`, `OscillatorNode`, `AudioBufferSourceNode`, `AnalyserNode`, `BiquadFilterNode`), and W3C WebCodecs (`VideoFrame`, `AudioData`, `EncodedVideoChunk`, `EncodedAudioChunk`, `VideoDecoder`/`VideoEncoder`/`AudioDecoder`/`AudioEncoder`, VP8 keyframe bridge), clearing the final 7 `KNOWN` cases. Still open beyond the 25-case oracle: streaming container demuxers (MP4/WebM/Ogg/MP3), compressed audio/video codecs (H.264/VP9/AV1/Opus/AAC/Vorbis), and hardware audio playback.

**#1464** (27 December 2026) lands the container-demux first piece of this
row's open list: MP4 (ISO/IEC 14496-12 and QuickTime's dialect) and Ogg
(RFC 3533) demux to sample tables and identified codecs
([`docs/phases/1464-media-container-demux.md`](docs/phases/1464-media-container-demux.md),
[finding 1464](docs/findings/1464-the-samples-were-counted-and-never-located.md)).
PCM tracks (`twos`, `sowt`, `raw `, `lpcm`, ISO's `ipcm`/`fpcm` per its
`pcmC`) decode through the WAVE path; every compressed codec (AAC, H.264,
HEVC, Opus, Vorbis, FLAC, ALAC) and fragmented MP4 is refused with its
recorded reason; the oracle's demux half grades ten fixtures three ways
(manifest, independent spec parsers, and ffmpeg's own demux through the
PyAV wheel — the engine's PCM decode matches ffmpeg's decode md5 exactly),
plus six refusals and fuzz. **#1505** (27 December 2026) lands the WebM piece of the same open list:
the EBML/Matroska layer (RFC 8794 + Matroska) demuxes to tracks and
blocks — DocType, Info's scale and duration, Tracks' entries, Clusters'
SimpleBlocks/BlockGroups with Xiph, fixed and EBML lacing, every frame
located, counted and timestamped
([`docs/phases/1505-webm-demux.md`](docs/phases/1505-webm-demux.md),
[finding 1505](docs/findings/1505-the-muxer-holds-a-frame-the-file-does-not.md));
every codec WebM carries stays refused at decode; the oracle's demux half
grows to 60/60 with eight WebM fixtures graded three ways (manifest,
independent EBML parser, ffmpeg's own demux through the PyAV wheel).
every codec WebM carries stays refused at decode; the oracle's demux half
grows to 60/60 with eight WebM fixtures graded three ways (manifest,
independent EBML parser, ffmpeg's own demux through the PyAV wheel).
**#1537** (28 December 2026) lands the MP3 piece — the open list's last
container: the MPEG audio stream as its own container demuxes to frames
and durations — ID3v2 preambles skipped by syncsafe size, the MPEG audio
frame tables per version group, every frame located, counted and
sample-accurately timestamped, Xing/Info and VBRI read for the muxer's
own counts
([`docs/phases/1537-mp3-demux.md`](docs/phases/1537-mp3-demux.md),
[finding 1537](docs/findings/1537-the-muxer-counts-its-frames-before-the-flush.md));
every layer MPEG audio carries stays refused at decode; the oracle's
demux half grows to 153/153 with eight MP3 fixtures graded three ways,
in the file's own manifest `tests/conformance/media_demux_mp3.json`.

**#1566** (28 December 2026) lands the transport-stream piece of that
list: the MPEG transport stream (ISO/IEC 13818-1) demuxes to
programmes, tracks and PES samples — 188-byte packets with checked
sync, scrambling and continuity counters, PAT/PMT sections with their
CRC-32/MPEG checked (repeated tables update in place and keep their
samples), elementary tracks by stream_type with a programme's PCR
PID, and PES packets reassembled per PID with their PTS/DTS stamps,
every sample located by its file offset and sizes
([`docs/phases/1566-mpeg-transport-stream-demux.md`](docs/phases/1566-mpeg-transport-stream-demux.md),
[finding 1566](docs/findings/1566-a-field-read-at-the-wrong-shift-agrees-with-itself.md));
every compressed codec stays refused at decode. PSI sections and PES
headers that span TS packets are refused with their reason, and no
oracle manifest or `media_check` probe grades this container yet —
the suite's builder-crafted fixtures are its grading for now. The
MPEG program stream (PS), the compressed codecs themselves, and the
HTMLMediaElement wiring for these containers are still open.
**#1591** (29 December 2026) lands the program-stream piece of that
list: the MPEG program stream (ISO/IEC 13818-1 §2.5, ISO/IEC
11172-1) demuxes to packs, streams and PES samples — MPEG-1 and
MPEG-2 pack headers (SCR, mux rate, stuffing, every marker bit
checked), system headers with their buffer-bound entries, the
program stream map naming each stream id's type, and PES packets
located by their lengths under MPEG-1 and MPEG-2 headers with
PTS/DTS stamps, padding counted and skipped
([`docs/phases/1591-mpeg-program-stream-demux.md`](docs/phases/1591-mpeg-program-stream-demux.md),
[finding 1591](docs/findings/1591-the-reference-packet-is-not-the-pes-packet.md));
every compressed codec stays refused at decode. Unbounded PES
packets (length 0, split across packs) are one sample across their
packs since #1814, the PSM's CRC is read past unchecked as FFmpeg's demuxer
does, and no oracle manifest or `media_check` probe grades this
container yet — two real ffmpeg-muxed first-pack fixtures (one per
pack dialect, graded against FFmpeg's own reported offsets and
stamps) and builder-crafted streams are its grading for now. The
compressed codecs themselves and the HTMLMediaElement wiring for
these containers are still open.

**#1567** (29 December 2026) lands the compressed-codecs half's first
piece — the codec the demux pieces kept refusing: MPEG audio Layers I
and II decode to planar float PCM through the WAVE path's contract (the
allocation tables of B.2a-d, the quantizer classes of B.4, the
scalefactor selection of B.5, the requantization constants, and Annex
B's subband synthesis — matrix, per-channel ring, window), with the
decode graded against ffmpeg's own decode through the PyAV wheel under
a recorded difference bound of one s16 step
([`docs/phases/1567-mp3-layer-decode.md`](docs/phases/1567-mp3-layer-decode.md),
[finding 1567](docs/findings/1567-what-one-band-cannot-see.md)); the
oracle's demux half grows to 223/223, MPEG-TS (#1566) having landed
between the two pieces.

**#1624** (29 December 2026) grades the transport stream the way the
other containers are graded — #1566's finding recorded that no oracle
manifest or `media_check` probe graded it yet: the probe answers a TS
file's programmes, tracks, PES samples and stamps with the decode
refused by name, the generator gains the ts family (a hand-built TS
with every expectation the layout's own arithmetic gives, an
ffmpeg-muxed TS, and four refusals) in its own manifest
`tests/conformance/media_demux_ts.json`, and the oracle's demux half
gains an independent TS parser and grows to 286/286
([`docs/phases/1624-ts-demux.md`](docs/phases/1624-ts-demux.md),
[finding 1624](docs/findings/1624-a-crc-that-verified-itself.md)).
**#1699** (30 December 2026) grades the program stream the same way —
#1591's finding recorded that no oracle manifest or `media_check`
probe graded it yet: the probe answers a PS file's packs, system
bounds, map, tracks and PES samples with the decode refused by name,
the generator gains the ps family (a hand-built MPEG-2-dialect PS, a
hand-built MPEG-1-dialect PS, an ffmpeg-muxed PS, and four refusals)
in its own manifest `tests/conformance/media_demux_ps.json`, and the
oracle's demux half gains an independent PS parser and grows to
471/471 ([`docs/phases/1699-ps-demux.md`](docs/phases/1699-ps-demux.md),
[finding 1699](docs/findings/1699-the-merged-tree-is-not-the-tree.md)).
One absence is recorded there: #1636's unbounded-PES spanning merged
in the morning lot and was taken back when the watch reverted that
lot at midday, so main refused an unbounded PES again until #1814
re-landed the spanning and the spanning grading joined the manifest.
**#1704** (31 December 2026) lands the low-sampling-frequency
extension's tables #1567 recorded as their own piece: the Layers
I/II decoder reads MPEG-2 and MPEG-2.5 headers with the extension's
bitrate and sample-rate tables and selects Layer II's fifth
allocation table for every LSF stream, as ISO/IEC 13818-3 and
FFmpeg's `ff_mpa_l2_select_table` state it — the demux half
(#1537) had walked those frames for a year while the decode half
refused them ([`docs/phases/1704-lsf-mpeg-audio-decode.md`](docs/phases/1704-lsf-mpeg-audio-decode.md),
[finding 1704](docs/findings/1704-the-extension-has-its-own-table.md));
the mp3 family gains four LSF fixtures (encoded Layer II at
22.05 kHz mono and 24 kHz stereo, hand-built Layer I at 22.05 kHz
and MPEG-2.5 Layer II at 11.025 kHz) graded against FFmpeg's own
decode, and the demux half stands at 565/565.
**#1728** (31 December 2026) lands MPEG-1 Layer III — the piece
#1567 and #1704 both recorded as its own: side information and
scalefactors (scfsi reuse included), the bit reservoir with the
Xing/Info header frame skipped into it, the 34 Huffman codebooks
with the count-1 rewind rule, mid/side and intensity stereo, the
MDCT hybrid into the shared synthesis, and the LAME/Lavf tag's
gapless trim through the 529-sample priming
([`docs/phases/1728-mpeg1-layer-iii-decode.md`](docs/phases/1728-mpeg1-layer-iii-decode.md),
[finding 1728](docs/findings/1728-the-band-the-count1-region-filled.md));
the corpus's CBR, VBR and hand-built Layer III fixtures decode
within one s16 step of FFmpeg, exact frame counts. The LSF
extension's Layer III stays open.
**#1711** (31 December 2026) wires the element to the demuxed
containers — the wiring named open since #1464: the element's load
path sniffs every container the row's demuxers parse and answers what
the engine can honestly answer. Files whose audio decodes (WAV PCM,
an MP4's PCM tracks, MPEG audio's layers I and II and MPEG-1
layer III (the decoder #1728 landed) and the extension's layer III
(decoded since #1767, wired by #1806), a TS or PS audio track whose PES payload is
layer 1/2/3) load metadata —
`HAVE_ENOUGH_DATA`, the container's own duration (the MP4 track's
`mdhd` arithmetic, the MP3 demuxer's frames-times-samples, the
TS/PS PES PTS span over the 90 kHz clock), `buffered` and
`currentSrc` set; files whose codecs stay refused (vorbis, opus,
flac, AAC, avc1, every WebM codec) answer the
resource-selection failure the specification answers —
`MEDIA_ERR_SRC_NOT_SUPPORTED` with the codec's recorded refusal
reason, `HAVE_NOTHING`, NaN duration, `currentSrc` empty — so
`play()` rejects `NotSupportedError` instead of resolving into
silence. The corpus's `audio_video` half grows to 25 cases (38/38
with the demux-fixtures arms' families), and `canPlayType`'s answers
stay with a mended comment
([`docs/phases/1711-media-element-container-wiring.md`](docs/phases/1711-media-element-container-wiring.md),
[finding 1711](docs/findings/1711-the-demuxers-facts-are-not-the-elements-facts.md)).
The compressed codecs themselves stay open.
within one s16 step of FFmpeg, exact frame counts.
**#1767** (31 December 2026) lands the extension's Layer III on
the same machinery: the 8-bit main_data_begin side information
with one granule per frame, the 9-bit scalefac_compress expansion
and its band-count tables, six new rate tables (mixed blocks
with six long bands), the start/stop blocks' wider first region,
and the extension's power-of-two intensity ratios
([`docs/phases/1767-lsf-layer-iii-decode.md`](docs/phases/1767-lsf-layer-iii-decode.md),
[finding 1767](docs/findings/1767-twenty-seven-pairs-in-region-zero.md));
the mp3 family gains six LSF fixtures, every rate covered, and
the demux half stands at 760/760.
**#1806** (1 January 2027) wires the extension's Layer III into the
element — the identity #1767's decoder answered but #1711's load path
still refused by name at three sites: MPEG-2 and MPEG-2.5 Layer III
streams load metadata in the element (bare, ID3-tagged, and as TS/PS
PES payloads) with the containers' own duration arithmetic, suite
1711's refusal subcase and the corpus's refused case flip to loads,
and the stale "layer III stays refused" comments go
([`docs/phases/1806-the-extensions-layer-iii-loads-in-the-element.md`](docs/phases/1806-the-extensions-layer-iii-loads-in-the-element.md),
[finding 1806](docs/findings/1806-the-element-kept-the-decoders-refusal.md)).
The compressed codecs themselves stay open.
**#1814** (1 January 2027) re-lands the unbounded PES spanning #1636
landed and the same day's lot revert took back: a length-0 PES packet
is one sample across its packs (segments bounded by pack headers,
`Sample.unbounded`), ported from the recovered #1636 tree onto
today's parser; the oracle's refusal fixture becomes a spanning
fixture graded by the engine, the independent parser and the
manifest (demux 814/814), suites 1591 and 1699 flip their refusal
subcases, and the element refuses an unbounded audio PES by name —
its payload is chapters across packs, not one contiguous slice
([`docs/phases/1814-unbounded-pes-across-packs.md`](docs/phases/1814-unbounded-pes-across-packs.md),
[finding 1814](docs/findings/1814-the-merged-tree-is-not-the-tree-reland.md)).

## Files

`include/litebird/render/MediaAudioCodecs.hpp`, `src/render/MediaAudioCodecs.cpp`, `include/litebird/render/WebGL.hpp`, `src/render/WebGL.cpp`, `src/js/DomHtmlBindings.cpp`, `src/js/DomMediaBindings.cpp`, `tools/conformance/verify_media_webgl_codecs.py`, `tests/conformance/media_webgl_codecs.json`, `tests/suites/253-html-media-element-state.cpp`, `tests/suites/275-webgl-software-pipeline.cpp`, `tests/suites/287-media-audio-mse-and-webcodecs.cpp`, `tests/render/reftests.json`

## Described in

[`docs/phases/229-media-webgl-and-codecs-oracle.md`](docs/phases/229-media-webgl-and-codecs-oracle.md), [finding 233](docs/findings/233-audio-video-webgl-and-codecs-unmeasured.md); [`docs/phases/253-an-honest-media-element.md`](docs/phases/253-an-honest-media-element.md), [finding 257](docs/findings/257-a-media-element-kept-nothing.md); [`docs/phases/275-webgl-software-pipeline.md`](docs/phases/275-webgl-software-pipeline.md), [finding 279](docs/findings/279-webgl-contexts-and-rasterizer-were-missing.md); [`docs/phases/287-media-audio-mse-and-webcodecs.md`](docs/phases/287-media-audio-mse-and-webcodecs.md), [finding 292](docs/findings/292-media-decode-mse-web-audio-and-webcodecs-were-missing.md); WHATWG HTML §4.8.11 & §4.12.5, W3C MSE, W3C Web Audio, W3C WebCodecs, Khronos WebGL 1.0/2.0

## Note

**25/25 PASS (0 `KNOWN`) across `audio_video`, `webcodecs`, and `webgl` as of Phase 287** (plus `webgl_clear_paints_canvas_green` in `reftests.json`). Next: compressed container/codec demux & decode (MP4/WebM/Opus/AAC/H.264/VP9/AV1)
