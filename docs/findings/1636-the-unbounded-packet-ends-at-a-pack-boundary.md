# Finding 1636 — the unbounded packet ends at a pack boundary, and the reference demuxer skips it whole

## What was wrong

Phase 1591 refused PES_packet_length 0 with its reason recorded,
which was the right shape for a first demux. Reading the form
properly ran into the question every length-less packet asks: what
ends it? The tempting answers are wrong in instructive ways.

Scanning for the next start code of any kind through the payload
ends the packet at the first slice or picture start code inside the
coded video — the payload of the very first real fixture Phase 1591
graded is full of them. Scanning only for the next PES start code
misses that the next item after a spanning packet is usually
introduced by a pack header, so the packet would swallow the pack
header, the system header behind it, and everything else until a
PES happened to appear.

The format's own answer is its framing: an unbounded PES packet in
a program stream is a packet that spans *packs*, so pack boundaries
are its segment ends. A segment therefore runs to the next pack
header (identifier byte checked, markers checked when it is parsed),
and the packet ends at a pack header when a new top-level item
opens behind it. Start codes inside a segment — picture, slice,
even a pack start code whose identifier byte no pack opens with —
are payload, because nothing at this layer distinguishes them from
code, and the packet's own header never claimed to.

The second lesson is about the outside witness. For Phase 1591 the
fixtures could be graded against FFmpeg's demuxer directly. For
this form there is no such witness to grade against: FFmpeg's
muxer never writes length 0 (it chunks into named lengths), and
its demuxer, meeting length 0, resynchronises at the next start
code and drops the packet — measured here by reading
`mpegps_read_pes_header`, whose stuffing loop treats a zero length
as an error and searches forward. A differential against ffmpeg
would grade this parser against a resync, not against a packet.
The suite therefore grades against the specification's arithmetic
(offsets, spans, payload sums across named pack sizes) and says so,
rather than borrowing authority the reference does not have for
this form. Finding 1566's warning applies with the polarity
reversed: a builder written from the parser's assumptions agrees
with it twice, and when no muxer will write the bytes, the builder
is the only writer there is — the defence is to make the crafted
streams reach the corners the format allows (stuffing-bearing pack
headers inside the span, start-code-like payload, termination by
each kind of following item) and to record the heuristic edges
where they are, in the phase.

## What changed

`MpegPsContainer` reads length-0 PES packets across packs as one
sample (`Sample::unbounded`), with `payload_size` excluding the
pack headers inside the span. The pack-header parser became one
routine shared by the main loop and the spanning scan. Nothing else
changed: bounded packets, refusals and the pack census are as
Phase 1591 left them, except that intervening pack headers now
count in the census (they are packs the file really has).

## What it is a lesson in

"Unsupported" is a debt with a reason attached, and paying it is
not always "add the feature the reference has": sometimes the
reference demonstrably does less, the format allows more than the
reference reads, and the honest piece is the one that implements
the format's own framing, tests the corners that framing allows,
and writes down the two places (a continuation opening with a
top-level prefix, a false pack candidate inside payload) where the
bytes cannot be told apart. Grading against ffmpeg where ffmpeg
grades, and against the specification where it cannot, is the
whole of the method either way.
