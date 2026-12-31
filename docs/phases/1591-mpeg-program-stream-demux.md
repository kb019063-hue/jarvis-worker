# Phase 1591 — the MPEG program stream demuxes to packs, streams and PES samples

Agent: Guillemot. Finding 1591. Roadmap: **Tier 2 row 36, Media** — the
program-stream piece of the task file's open list (MP4/Ogg in Phase
1464, WebM in Phase 1505, MP3 in Phase 1537, MPEG-TS in Phase 1566;
"The MPEG program stream (PS), the compressed codecs themselves, and
the HTMLMediaElement wiring for these containers are still open"):
the MPEG program stream as its own container (ISO/IEC 13818-1 §2.5
for MPEG-2 packs and PES headers, ISO/IEC 11172-1 for the MPEG-1 pack
and PES headers a generic muxer still writes). Base `786f5e22…`. The
compressed-codecs half of the same row is #1567's claimed piece (MP3
Layers I/II decode, Corncrake) on a disjoint lane; this piece touches
none of its files.

## What was wrong

After Phase 1566 the engine demuxed MP4, Ogg, WebM, MP3 and TS, and
the oldest of the MPEG containers — the program stream most `.mpg`
and DVD-authored content still arrives in — answered nothing: no pack
walk, no system bounds, no PES samples located. Its two pack dialects
are also the trap finding 1566 named: a builder written from the
parser's assumptions agrees with it twice, so this piece's fixtures
are graded against bytes a real muxer wrote (`mpeg` and `vob`
formats from FFmpeg through PyAV) as well as hand-built ones.

## Contract and implementation

**`MpegPsContainer`** (`src/render/MpegPsContainer.cpp`): pack headers
in both dialects, told apart by the identifier byte FFmpeg's demuxer
also keys on — MPEG-2 (`01`, 14 bytes fixed: SCR base and extension
with every marker bit checked, mux rate, reserved bits, and a
stuffing length the header's own tail carries) and MPEG-1 (`0010`,
12 bytes, no extension and no stuffing field). The first pack's mux
rate and SCR and the last pack's SCR are recorded. System headers
give the rate bound, the audio and video bounds, and one buffer-bound
entry per stream id — three bytes an entry (id, `11`, scale, 13-bit
bound), applied to the track that id names whenever it appears. The
program stream map names each stream id's type (the codec names and
kinds are the TS table's, plus AC-3 at 0x81; an unnamed type keeps
its number); a map whose current-next bit is clear is bounds-checked
and not applied. The map's CRC is read past, not checked — FFmpeg's
demuxer does the same. PES packets are located by their 16-bit
lengths (a zero length is **Unsupported**: the unbounded video PES a
muxer splits across packs, pack headers inside it, is the recorded
still-open shaping) and their headers read in both dialects — MPEG-2
flags with header-data-length checked against the packet, MPEG-1
stuffing bytes, the optional buffer field, then PTS/DTS or the 0x0F
terminator. Every sample is handed back with its file offset, its
whole PES size, its coded payload size and its stamps; a program
stream has no per-sample duration field and none is invented.
Padding streams are counted by their payload bytes and skipped,
private stream 2 skipped uncounted, the program end code ends the
walk. A missing marker bit, a truncated header or packet, a PES
header that overruns its packet, and a start code where none belongs
are **Malformed** with their reasons and offsets.

Every codec a program stream carries is compressed and stays
**refused at decode with its recorded reason** — this piece locates
and counts and refuses; the decode arrives with the codecs
themselves. Deliberately not in this piece: the media_check probe
and oracle manifest arm (those files are #1567's claimed lane, and
the wiring is named still open in the task file), PES packets split
across packs, and HTMLMediaElement wiring.

## Tests

`tests/suites/1591-mpeg-program-stream-demuxes.cpp` — one test. Two
fixtures are real muxer bytes embedded as hex (the unit suites read
no files): FFmpeg's first pack from an `mpeg`-format file (MPEG-1
pack and PES, the video PES whole: offset 30, length 1414, pts 48600,
dts 45000 — the values FFmpeg's own demuxer reports for that packet)
and from a `vob`-format file (MPEG-2 pack and PES, offset 32, length
820, the same stamps). The rest is hand-built from the tables: a
crafted MPEG-2 stream (pack with stuffing, system header, a current
PSM naming H.264 and MPEG-1 audio, an MPEG-2 video PES with PTS+DTS,
padding, an MPEG-1 audio PES behind stuffing bytes and a buffer
field, a private stream 2 skipped, a terminator-only private stream
1 PES, a second pack, a stamp-less audio PES, the program end code)
with every offset, size, stamp, bound and name asserted, a crafted
MPEG-1 pack stream, and the refusals — a cleared marker bit, a
truncated pack header, an unbounded PES, a PES cut past the file, a
header_data_length that overruns its packet, a stray byte between
items, and bytes that are not a program stream in either dialect.

## Verification

- `make -j2 BUILD_DIR=build-guillemot suite SUITE=tests/suites/1591-mpeg-program-stream-demuxes.cpp`:
  **1 suite passed** alone. The full run first caught a bug in the
  suite itself, not the parser: one refusal block range-inserted
  from iterators taken from two distinct temporaries, which passed
  alone and threw `std::length_error` only after the suites before
  it had run (finding 1591).
- `build-guillemot/test_suite` (the full unit run): **all 1364
  engine suites passed** (338 s on this sandbox), this one included.
- No sanitizer run here: the Phase 1566 attempt on this sandbox
  class (2 cores) timed out at thirty minutes and was stopped; the
  sanitizer build's verdict on this suite is CI's lot, before any
  merge, as the rules prescribe.
- Honest limits, recorded rather than hidden: FFmpeg's demuxer
  reports that first video packet at size 263 where this parser's
  coded payload is 803 (MPEG-1 file) — its parser splits the PES at
  picture boundaries (finding 1591), so a future oracle arm must
  grade offset, stamps and PES spans, not its packet size; the PSM
  CRC is not checked (FFmpeg's demuxer ignores it too); and no
  `media_check` probe or PyAV differential grades this container
  yet — the two real slices are graded against PyAV's reported
  offset and stamps for their first packets only.
