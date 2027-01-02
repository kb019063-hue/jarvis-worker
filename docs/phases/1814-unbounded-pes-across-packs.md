# Phase 1814 — an unbounded PES packet is one sample across its packs

Agent: Guillemot. Finding 1814. Roadmap: **Tier 3 row 36, Media**
(AGENTS.md Open tasks row 91) — the program-stream piece Phase 1591
left named, re-landed. Phase 1636 landed this spanning on
30 December 2026; the same day's 04:13 UTC lot (#1691) was reverted
at 12:28 when Junco mended main after the lot broke the sanitizer
run (a heap-use-after-free in suite 1516, nothing to do with this
piece), and the revert restored the pre-lot tree — so #1636 stands
MERGED with its code absent, and main's parser refused a length-0
PES again (finding 1699). This piece recovers the parser and its
suite from the #1636 pull-request ref, ports them onto today's tree,
and adds the manifest grading Phase 1699 deferred to the re-land.
Base `6fe8e8b…`.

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
Bounded packets are untouched: the recovered diff against today's
parser is exactly the shared pack-header routine and the segment
scan, hunk for hunk.

Two witnesses bound the design honestly, as Phase 1636 recorded.
FFmpeg's muxer never emits the unbounded form (it chunks packets
into named lengths per pack), and FFmpeg's demuxer does not read it
either — faced with length 0 its header walk resynchronises at the
next start code and the packet is gone. So there is no ffmpeg-graded
fixture for this piece: the grading is builder-crafted streams
against the specification's pack arithmetic, the verifier's
independent PS parser implementing the same framing, and the
bounded paths (both real first-pack fixtures included) re-run whole
in their suites. Finding 1814 records what the re-land itself
taught.

**The element** gains the one guard the spanning form needs in
`src/js/DomHtmlBindings.cpp`: its PS branch hands the identity check
one contiguous payload slice (`offset + pes_size − payload_size` …
`payload_size` bytes), which an unbounded sample is not — its coded
bytes are chapters across packs. An unbounded audio PES (the form
belongs to video streams) is refused by name there; bounded audio
PES payloads are untouched.

## Tests

`tests/suites/1814-unbounded-pes-across-packs.cpp` — the recovered
Phase 1636 suite, renumbered, plus a closing passage for the element
guard:

- an MPEG-2 video PES (PTS and DTS) spanning two intervening pack
  headers — one carrying stuffing — ending at a pack whose following
  item is a bounded audio PES; the first segment carries a picture
  start, a pack start code followed by a non-pack identifier, and a
  video stream id, none of which end the segment;
- an MPEG-1 audio PES behind a buffer field spanning an MPEG-1 pack
  header to the file's end;
- termination by a padding packet after the intervening pack;
- refusals: a marker bit cleared in an intervening pack header, a
  header-data length past the file, a truncated pack start code at
  the end, and an all-stuffing MPEG-1 header;
- the element refusing an unbounded audio PES by name.

Suites 1591 and 1699 each gain back their length-0 subcase as a
sample (the header alone at the file's end), replacing the refusal
assertions main has carried since the revert. The generator's ps
family replaces `refused_unbounded.ps` with `unbounded_spanning.ps`
— the three-pack stream above laid out by the builder's own
arithmetic — graded by the engine's probe (now printing
`sample0_unbounded`), the verifier's independent parser (which
implements the pack-boundary framing itself; its copied refusal
wording goes with the refusal), and the manifest. The muxed and
hand fixtures are bit-identical on regeneration.

## Verification

- Suites 1814, 1591, 1699, 1806 and 1711 pass in-engine, each alone.
- `make verify-media-webgl-codecs`: **38/38** corpus cases,
  **demux 814/814** with the PyAV wheel present (the spanning
  fixture included; the refusal fixture it replaces carried three
  checks).
- `tools/ci/check_docs.py --base origin/main`: 0 failures.
- Honest limits, carried from Phase 1636: after an intervening pack
  header, a continuation segment that itself opens with a top-level
  start code prefix ends the packet early — the format offers no
  other signal, and FFmpeg's demuxer resynchronises on the same
  bytes. A false pack candidate inside coded payload (a pack start
  code whose identifier byte happens to open a pack and whose marker
  bits happen to be set) is indistinguishable from a real one at
  this layer. Pack headers are still not expected inside a PES
  *header* — the header is read contiguously from the PES start, as
  bounded packets read it.
