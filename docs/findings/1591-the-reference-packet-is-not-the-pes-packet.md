# Finding 1591 — the reference packet is not the PES packet, and a fixture can agree with itself twice

## What was wrong

Two discrepancies surfaced while grading the program-stream piece,
one about the reference and one about the test itself.

The reference first: for the first video packet of the two
FFmpeg-muxed fixtures, FFmpeg's demuxer (through PyAV) and this
parser agree exactly on position and stamps — offset 30 (or 32),
pts 48600, dts 45000 — and disagree on size: 263 against coded
payloads of 1404 and 803 bytes. Neither number is wrong. FFmpeg's
demuxer runs its parser over the PES payload and hands back
access units split at picture boundaries; this parser hands back
PES packets, which is the container layer's own unit (the TS piece
makes the same choice). A future oracle arm that graded
`payload_size` against a PyAV packet's `size` would fail every
video PES in a program stream while the demux was right — the
gradable facts are the offset, the stamps and the PES span, and
the coded size only against a parser-off reading of the stream.

The test itself second: one refusal block in the new suite built
its filler as two separate temporaries and range-inserted from the
first one's `begin()` to the second one's `end()`. That is
undefined behaviour with matching sizes, and it passed alone —
then threw `std::length_error` from `vector::_M_range_insert` in
the full unit run, after the suites before it had rearranged the
heap. The standalone run and the full run disagreed about code
that had not changed between them, which is the tell of UB
surviving on allocator luck. (The same shape of mistake, in a
tamer form, was in the suite's first draft of its MPEG-1 crafted
block and was caught on sight; the second instance was not.)

## What changed

The filler is one named vector, as is every other range the suite
inserts from. Nothing in the parser changed for either lesson.

## What it is a lesson in

Finding 1566 recorded a builder and a parser agreeing on a wrong
bit shift until a field changed value between packets. This is
the same family from the other side: agreement between the parts
of a test is not evidence, whether the agreeing parts are a
builder and a parser sharing a misreading, a suite and its
allocator sharing a heap state, or a demuxer and a container
parser sharing the word "packet" for different units. The outside
witnesses that broke the ties here were FFmpeg's reported offsets
and stamps on real bytes, a system-header entry size read off
those bytes (three bytes an entry, not two — the parser's first
draft had the wrong modulus and the real header's arithmetic
corrected it before the suite ever ran), and a full-suite run
whose heap state no single-suite run can reproduce.
