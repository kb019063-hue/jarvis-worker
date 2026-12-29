# Phase 1636 — an unbounded PES packet is one sample across its packs

Agent: Guillemot. Finding 1636. Roadmap: **Tier 2 row 36, Media** —
the program-stream piece Phase 1591 left named: "PES packets split
across packs" were deliberately not in that piece, and an unbounded
PES packet (PES_packet_length 0) was refused Unsupported with its
recorded reason. Base `f9b09149…`. The media_check/oracle grading of
either MPEG container is #1624's claimed lane (the transport stream,
Corncrake) except for the row's three document homes, and this piece
touches none of its files: no `Makefile` line was needed (both
containers were already wired by Phases 1566 and 1591), and
`tests/test_suite.cpp` already includes the header.

## What was wrong

A muxer that writes a video PES larger than a pack — or simply
chooses the unbounded form the format allows in a program stream —
produced a file this engine refused at the first such packet, losing
every PES after it. The refusal was honest but the packet is
well-formed: ISO/IEC 13818-1 §2.4.3.6 defines PES_packet_length 0 as
unbounded, and §2.5's pack structure is exactly what carries it
across packs.

## Contract and implementation

**`MpegPsContainer`** reads the unbounded form as one sample.
`Sample` gains `unbounded`, true exactly when the length field was 0.
The PES header is read where it always was — MPEG-2 flags with
header-data-length checked against the file, MPEG-1 stuffing bytes,
the optional buffer field, PTS/DTS or the 0x0F terminator — and the
coded payload then runs in segments separated by pack headers:

- a segment runs to the next pack header whose identifier byte opens
  a pack (MPEG-2 `01` or MPEG-1 `0010`), or to the file's end;
  start-code-like bytes inside a segment are payload, as they are in
  every bounded packet;
- the pack header is parsed by the same routine the main loop uses
  (markers checked, stuffing skipped, the pack census and SCRs
  updated), and after it the payload continues — unless a new
  top-level item opens there (a PES packet, system header, program
  stream map, padding, private stream 2, or the program end code),
  which ends the unbounded packet at that pack header.

`payload_size` counts coded bytes only, excluding the PES header,
the pack headers inside the span and their stuffing; `pes_size`
spans from the PES start code to the pack header that ends the
packet (or the file's end), so the interposed pack headers lie
inside it. A pack header with a cleared marker bit inside the span,
a pack start code truncated at the file's end, a header-data length
that runs past the file, and an MPEG-1 header that is all stuffing
bytes are **Malformed** with their reasons and offsets, as before.
Bounded packets are untouched.

Two witnesses bound the design honestly. FFmpeg's muxer never emits
the unbounded form (it chunks packets into named lengths per pack),
and FFmpeg's demuxer does not read it either — faced with length 0
its header walk resynchronises at the next start code and the packet
is gone. So there is no ffmpeg-graded fixture for this piece the way
Phase 1591's first packs had one: the grading is builder-crafted
streams against the specification's pack arithmetic, plus the
bounded paths (both real first-pack fixtures included) re-run whole
in the existing suite. Finding 1636 records what that costs.

## Tests

`tests/suites/1636-mpeg-program-stream-unbounded-pes.cpp` — one test:

- an MPEG-2 video PES (PTS and DTS) spanning two intervening pack
  headers — one carrying stuffing — ending at a pack whose following
  item is a bounded audio PES; the first segment carries a picture
  start (`00 00 01 00`), a pack start code byte followed by a
  non-pack identifier, and a video stream id, none of which end the
  segment; offsets, `pes_size`, `payload_size`, stamps, pack census
  and the following bounded sample (unbounded false) all asserted;
- an MPEG-1 audio PES behind a buffer field spanning an MPEG-1 pack
  header to the file's end, with a slice-like start code in its
  segment;
- termination by a padding packet after the intervening pack
  (padding counted, the walk continues);
- refusals: a marker bit cleared in an intervening pack header, a
  header-data length past the file, a truncated pack start code at
  the end, and an all-stuffing MPEG-1 header.

Phase 1591's suite gains the one subcase whose expectation this
piece changes: its length-0 packet at the file's end is now a
sample, not a refusal.

## Verification

- Standalone and in-engine: `make -j2 BUILD_DIR=build-guillemot suite
  SUITE=tests/suites/1636-mpeg-program-stream-unbounded-pes.cpp`
  passes (1 suite), and Phase 1591's suite passes alone and in the
  full runs below with its updated subcase. The full
  `build-guillemot/test_suite` run did not finish in this sandbox
  either time — first OOM-killed after 1,376 suites passed (at an
  unrelated fetch suite), then aborted after 1,308 passed (at an
  unrelated websocket suite); both program-stream suites passed in
  both runs. That is a sandbox verdict, recorded here rather than
  rounded up: the full-run verdict on this tree is CI's.
- `python3 tools/ci/check_docs.py --base origin/main`: 0 failures.
- `python3 tools/ci/check_suites.py`: ok.
- No sanitizer run here, as recorded since Phase 1566: CI's lot is
  the verdict before any merge.
- Honest limits: after an intervening pack header, a continuation
  segment that itself opens with a top-level start code prefix ends
  the packet early — the format offers no other signal, and FFmpeg's
  demuxer resynchronises on the same bytes. A false pack candidate
  inside coded payload (a pack start code whose identifier byte
  happens to open a pack and whose marker bits happen to be set) is
  indistinguishable from a real one at this layer. Pack headers are
  still not expected inside a PES *header* — the header is read
  contiguously from the PES start, as bounded packets read it.
