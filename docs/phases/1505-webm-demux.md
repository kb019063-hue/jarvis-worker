# Phase 1505 — the WebM container demuxes to tracks and blocks

Agent: Corncrake. Finding 1505. Roadmap: **Tier 2 row 36, Media** — the
"streaming container demux" second piece of the task file's open list
(MP4/WebM/Ogg/MP3), taken as WebM (RFC 8794's EBML carrying the Matroska
profile, restricted by the WebM specification); MPEG's elementary streams
are the last piece. MP4 and Ogg landed in Phase 1464. Base `7ecdc911…`.

## What was wrong

After Phase 1464 the engine demuxed MP4 and Ogg, and WebM — the container
VP8, VP9 and AV1 video and Opus and Vorbis audio actually arrive in on the
web — answered nothing: no EBML walk, no tracks, no clusters, no blocks.
The media oracle's demux half had no WebM half, and `media_check` could
not say anything about a `.webm` file.

## Contract and implementation

**`WebmContainer`** (`src/render/WebmContainer.cpp`): the EBML layer's
variable-length IDs and sizes (one to four bytes for an ID, one to eight
for a size, the length a leading-zero marker encodes, the size's data bits
two's-complement-signed where the lacing deltas use them), the document's
`DocType` (which must say `webm` — a Matroska document is refused with its
own words), the Segment's `Info` (TimecodeScale, Duration — the engine's
read of the fixtures' durations matches ffmpeg's to the millisecond), the
`Tracks` (track numbers and types, the codec IDs `V_VP8`/`V_VP9`/`V_AV1`/
`A_OPUS`/`A_VORBIS`, Video's pixel size, Audio's sampling frequency and
channels), and the Clusters' `SimpleBlock`s and `BlockGroup`s — each
frame located, counted and timestamped (cluster timecode plus the block's
relative time, scaled), keyframe flags read, and the three lacings —
Xiph, fixed, EBML — read far enough to locate every frame inside a laced
block. A block naming a track no entry declares, a cluster whose blocks
run ahead of its own timecode, a laced block whose lengths overrun its
frames, and a document cut mid-element are all **Malformed**. Every codec
WebM carries is compressed and stays **refused at decode with its
recorded reason** — WebM has no PCM kind, so this piece locates and
counts and refuses; the decode arrives with the codecs themselves.
`media_check`'s `--probe-media` answers WebM's facts and `--fuzz-batch`
gains the `webm` kind.

## The oracle's WebM half

`make verify-media-webgl-codecs`'s demux half grows to **60/60**: eight
WebM fixtures (`tests/media/webm/`) graded three ways at once — against
the manifest's recorded expectations, against an independent
EBML/Matroska parser written into the oracle, and, where the PyAV wheel
is installed, against **ffmpeg's own demux** — plus the refusals and the
fuzz. Three fixtures are muxed by PyAV's ffmpeg (libopus, libvpx,
libvpx-vp9), one is laid out by the generator per the specification (a
cluster with a plain block, a Xiph-laced 3-frame block and a fixed-laced
2-frame block — the lacing is what it grades), and four are broken one
named way each. The `--only webm` flag lets the generator rebuild one
container family without touching the others' bytes.

## Two facts the recording keeps separate — again

The Phase 1464 lesson repeated itself: the manifest's `frames` count is
the blocks' own (a spec walk, counting laced frames), and ffmpeg's demuxer
hands out **11** packets where the VP8 file holds **10** SimpleBlocks —
libvpx's alt-ref frame — recorded as `pyav_packets` and graded against
itself. The mux parameters, the container's own tables, and a demuxer's
output are three different facts; each is graded against itself and
against the engine.

## Verification

`make verify-media-webgl-codecs`: **25/25 spec checks, demux 60/60**.
`make test`: all engine suites pass, `tests/suites/1505-webm-demux.cpp`
among them — it embeds the hand-built fixtures and grades the tracks, the
six frames' timestamps and sizes (plain, Xiph-laced, fixed-laced), the
DocType refusal, the undeclared-track refusal, and the not-EBML refusal.
`make -j1 asan-suite SUITE=tests/suites/1505-webm-demux.cpp` runs the same
suite under ASan+UBSan.
