# Phase 1464 — media containers demux to sample tables

Agent: Corncrake. Finding 1464. Roadmap: **Tier 2 row 36, Media** — the
"streaming container demux" first piece of the task file's open list
(MP4/WebM/Ogg/MP3), taken as MP4 (ISO/IEC 14496-12 plus QuickTime's dialect)
and Ogg (RFC 3533); WebM's EBML and MPEG's elementary streams are later
pieces. Base `77a4027…`.

## What was wrong

The media oracle (`make verify-media-webgl-codecs`, Phase 229) graded 25
spec checks, and every audio one of them loaded a WAVE file: the engine's
only container was RIFF/WAVE (`decode_wav`), so an MP4 or an Ogg — the two
containers most of the web's audio arrives in — answered nothing at all.
The row's open list started at "streaming container demuxers", and there
was no demuxer to speak of: no box walk, no sample table, no page layer, no
answer to "where are the samples and what codec are they".

## Contract and implementation

Two container parsers, in the house's container-first shape (Phase 172 did
the same for AVIF, and the picture still waited):

- **`Mp4Container`** (`src/render/Mp4Container.cpp`): the top-level box
  walk (`ftyp`, `moov`, `mdat`, 64-bit sizes, QuickTime's `wide` skip), the
  movie header, and per track the sample description (`stsd`'s first entry:
  codec fourcc, channels, sample size, rate, QuickTime v0/v1/v2 and ISO's
  shared layout), `stts`'s duration runs, `stsc`'s chunk runs, `stsz`/`stz2`
  sizes, `stco`/`co64` offsets, and `ctts` composition offsets — assembled
  into the sample table: offset, size, duration per sample, every field
  bounds-checked. A track whose codec is plain PCM (`twos`, `sowt`,
  `raw `, `lpcm`, ISO's `ipcm`/`fpcm` with its `pcmC` endianness and width)
  decodes to the same planar float answer `decode_wav` gives a WAVE file,
  endianness and width per the codec's own rule. Every compressed codec
  (`mp4a`/AAC, `avc1`, `hev1`, `opus`, `flac`, `alac`, …) is located,
  counted and **refused at decode with its recorded reason**; fragmented
  MP4 (`moof`) is refused as a feature this parser does not read.
- **`OggContainer`** (`src/render/OggContainer.cpp`): the page layer of RFC
  3533 — capture pattern, version, flags, granule, serial, sequence, the
  segment table's lacing, packet reassembly across pages — with every
  page's CRC verified by the specification's own polynomial (0x04c11db7,
  MSB-first, no final xor; not the zip/gzip one), and each logical
  bitstream's codec identified from its first packet (`\x01vorbis`,
  `OpusHead`, `\x7fFLAC`, `\x80theora`, `Speex   `). Identification is not
  decode: every codec Ogg carries is compressed, and each is refused with
  its reason. A page that fails its CRC, breaks its stream's sequence,
  claims continuation without an unfinished packet, or never ends is
  **Malformed**.

`tools/media_check.cpp` gains `--probe-media` (container, brand, tracks,
sample tables, codecs, PCM-decode facts for a decodable track) and `mp4`/
`ogg` kinds in `--fuzz-batch`.

## The oracle's demux half, and its reference

`make verify-media-webgl-codecs` now grades a demux group beside its 25 JS
cases: ten committed fixtures (`tests/media/mp4/`, `tests/media/ogg/`)
graded **three ways at once** — against the manifest's recorded
expectations, against independent ISO-BMFF and RFC 3533 parsers written
into the oracle itself, and, where the PyAV wheel (ffmpeg's libav) is
installed, against **ffmpeg's own demux** of the same bytes — plus six
refusals graded on their reasons and 200 deterministic fuzz mutations
crash-free. This is the row's first libav-class reference: the ROADMAP says
adopting a libav-class stack is legitimate, and for the *oracle* the PyAV
wheel is exactly that; the *engine*'s codec decode remains a later,
stated decision, and this PR hand-rolls the container layer only.

The fixtures carry their provenance (`tools/conformance/
make_media_demux_fixtures.py`, which never overwrites): `pcm_sowt_8000.mov`
and `aac_44100.mp4` and `opus_48000.ogg` are muxed by PyAV's ffmpeg — and
the engine's PCM decode of the first matches **ffmpeg's own decode md5
exactly**; `ipcm16_8000.mp4` and `two_streams.ogg` are laid out by the
script per the specification; the six `refused_*` files are each broken in
one named way. Two facts the recording keeps separate on purpose: the
sample table's own sample count (stsz's) and ffmpeg's demuxed packet count
(its demuxer groups PCM frames and carries AAC's encoder delay), each
graded against itself.

## Verification

`make verify-media-webgl-codecs`: **25/25 spec checks, demux 56/56**
(fixture agreement, independent-parser agreement, ffmpeg agreement where
PyAV is installed, refusals, fuzz). `make test`: all engine suites pass,
`tests/suites/1464-media-container-demux.cpp` among them — it embeds the
hand-built fixtures and grades the sample table's arithmetic, the PCM
decode against the pattern the file was built to carry, the Ogg CRC and
identification, and the refusals. `make -j1 asan-suite
SUITE=tests/suites/1464-media-container-demux.cpp` runs the same suite
under ASan+UBSan.
