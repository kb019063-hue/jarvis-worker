# Phase 1566 — the MPEG transport stream demuxes to programmes, tracks and PES samples

Agent: Guillemot. Finding 1566. Roadmap: **Tier 2 row 36, Media** — the
transport-stream piece of the task file's open list (MP4/Ogg in Phase
1464, WebM in Phase 1505, MP3 in Phase 1537): the MPEG transport
stream as its own container (ISO/IEC 13818-1). The MPEG program stream
(PS) is the container work still open, with the codecs themselves
open behind it. Base `fe1c678a…`.

## What was wrong

After Phase 1537 the engine demuxed MP4, Ogg, WebM and MP3, and the
format broadcast and most capture files still arrive in — the MPEG
transport stream — answered nothing: no packet walk, no programme
tables, no samples located. The row has named this piece open since
the demux list was first written down, and every container before it
refused the others the same way Phase 1537 recorded for MP3.

## Contract and implementation

**`MpegTsContainer`** (`src/render/MpegTsContainer.cpp`): 188-byte TS
packets (the sync byte, the 13-bit PID, the scrambling control —
scrambled packets **Unsupported** with their reason — the
adaptation_field_control and the continuity counter, whose jump on a
PID is **Malformed**, a discontinuity indicator in an adaptation
field resetting the expectation and null packets (PID 0x1FFF) held to
no counter at all). The PAT (table 0x00 on PID 0) is read with its
CRC-32/MPEG checked and its programmes told to their PMT PIDs; the
PMT (table 0x02) gives the programme's PCR PID and its elementary
streams — stream_type, PID, and the kind and codec name the type
table gives (an unnamed type keeps its number in
`unknown stream type 0x..` and reads as data). A repeated PAT/PMT
updates its entries in place and keeps the samples their PIDs have
already been handed, because broadcast streams repeat both tables
many times a second. On an elementary PID, PES packets are
reassembled across TS packets: the start code, the stream id, the
optional header's PTS/DTS stamps (33-bit, 90 kHz, marker bits checked;
the forbidden PTS_DTS value **Malformed**) and the coded payload —
each sample handed back with the file offset of its PES start code,
its whole PES size, its coded payload size, and its stamps. Payload
packets on a PID no PMT has named are counted and not recorded, and a
PES that starts before its PMT (a mid-stream join) opens its sample
at the next start unit. Sync loss, a truncated final packet, a
section past its CRC's own minimum, and a PAT/PRM section whose CRC
does not match its bytes are **Malformed** with their reasons; a PAT
or PMT section that spans TS packets and a PES header that spans its
first packet are **Unsupported** with theirs — both are recorded
still-open shaping, not silent skips.

Every codec a transport stream carries (H.264, HEVC, AAC, AC-3, …) is
a compressed codec and stays **refused at decode with its recorded
reason** — this piece locates and counts and refuses; the decode
arrives with the codecs themselves. This piece is deliberately the
container layer only: no `media_check` probe or oracle manifest arm
yet (the suite below is its grading, and the oracle wiring is named
still open in the task file), no program-stream (PS) demux, and no
HTMLMediaElement wiring.

## Tests

`tests/suites/1566-mpeg-transport-stream-demuxes.cpp` — one test, its
fixtures built from the specification's tables in the suite itself
(the unit suites read no files): a PAT/PMT pair sent twice around
three PES packets (a 300-byte video PES over two TS packets with
PTS+DTS, a 50-byte audio PES with PTS only, a second video PES), a
null packet, every sample's offset, sizes, stream id and stamps
asserted number for number, an unnamed stream type keeping its
number, and the refusals — a file cut mid-packet, sync lost at the
fourth packet, a scrambled packet, a continuity counter that jumps, a
PAT whose CRC no longer matches, payload on an elementary PID with
no PES start code, sync bytes with no PAT, and bytes that are not a
transport stream at all. The builder's CRC is pinned to the
CRC-32/MPEG check value for `"123456789"` (`0x0376E6E7`), so the
sections handed to the parser are the standard's bytes.

## Verification

- `make -j2 BUILD_DIR=build-guillemot suite SUITE=tests/suites/1566-mpeg-transport-stream-demuxes.cpp`:
  **1 suite passed** (`the_mpeg_transport_stream_demuxes_to_programmes_tracks_and_pes_samples`),
  after one real failure on the way: both the parser and the test
  builder first read adaptation_field_control from bits 3–2 of the
  third packet byte instead of bits 5–4, agreeing with each other
  until a full packet (control 1) followed a stuffed one (control 3)
  and the continuity counter appeared to jump (finding 1566).
- `build-guillemot/test_suite` (the full unit run): **all 1341 engine
  suites passed** (344 s on this sandbox), this one included.
- Sanitizer: `make -j2 asan-suite SUITE=tests/suites/1566-mpeg-transport-stream-demuxes.cpp`
  was attempted here after the push and did not finish inside this
  sandbox's window (2 cores); it was stopped rather than left to
  thrash the machine. The sanitizer build's verdict on this suite is
  CI's, before any merge, as the rules prescribe.
- `python3 tools/ci/check_suites.py`: ok (the suite is one file of its
  own, in the form of its README).
- `python3 tools/ci/check_docs.py`: 0 failures.
- Honest limits, recorded rather than hidden: PSI sections spanning
  packets and PES headers spanning their first packet are refused
  (Unsupported), not reassembled; samples are PES packets, so a
  video PES holding several coded pictures is one sample here until
  a codec layer splits it; and no oracle manifest, `media_check`
  probe or ffmpeg/PyAV differential grades this container yet — the
  suite's builder is written from the same tables as the parser, with
  the CRC check value and the packet-header dump as its outside
  witnesses (finding 1566).
