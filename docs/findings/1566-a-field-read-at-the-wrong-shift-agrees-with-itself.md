# Finding 1566 — a field read at the wrong shift agrees with itself

## What was wrong

The first build of Phase 1566 failed its own suite at the first
assertion that mattered: the parser answered Malformed, "the
continuity counter jumps on PID 257 at packet 3", for a stream its
builder had laid down with counters 0, 1. Dumping the packet headers
showed why, and it was not the counter: packet 2 (a full 184-byte
payload, adaptation_field_control 1) read cc 4 in the dump, packet 3
(a stuffed packet, control 3) read cc 13. Both the parser and the
suite's builder treated byte 3's bits 3–2 as
adaptation_field_control and shifted it by 2 — the standard
(ISO/IEC 13818-1 §2.4.3.2) puts the two scrambling bits at 7–6, the
adaptation control at **5–4**, and the continuity counter at 3–0.
Because the builder wrote the field at the same wrong shift the
parser read it from, the two agreed on every packet whose control
value matched the packet before it, and the only packet pair that
disagreed was a full packet following the PAT/PMT's stuffed ones —
the overlap bits (the control's low two bits landing inside the
counter's high bits) changed, and the counter appeared to jump.

## What changed

Both shifts became `<< 4` / `>> 4`, and the suite passed whole,
refusals included. Two witnesses were pinned in the suite so the
next shared misreading has less room: the builder's CRC-32/MPEG is
asserted against the algorithm's published check value
(`0x0376E6E7` for `"123456789"`), which no amount of agreement
between builder and parser can fake, and the fixture deliberately
carries every adaptation_field_control value (1 for the full packet,
3 for the stuffed ones, 2 for the null packet) in one stream, so a
field read at the wrong shift must survive three different overlaps,
not one.

## What it is a lesson in

A fixture builder written by the same hand as the parser is a second
implementation only where its inputs are pinned from outside the
pair — a check value, a dumped header, or a field forced through
values its neighbour fields cannot absorb. Where it is not, it
duplicates the misreading faithfully, and the suite passes on
everything except the one packet where the misreading stops being
self-consistent. The MP3 piece's oracle graded its fixtures a third
way (an independent Python walk and ffmpeg's own demux); this piece
has no third way yet, which is recorded in the phase as an honest
limit rather than dressed as coverage.
