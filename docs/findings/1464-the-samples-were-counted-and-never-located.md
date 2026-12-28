# Finding 1464 — the samples were counted and never located

## What was wrong

The media oracle could say "this engine answers `canPlayType` for audio",
and could not say one word about where a file's samples are. A container is
the difference between a codec and a file: an MP4 is a sample table wrapped
around coded bytes, and without walking it — `stsz` for sizes, `stsc` for
the chunk runs, `stco` for the offsets, `stts` for the times — the engine
could not even say how long a file claims to be, let alone refuse a codec
by name. The refusal list was shorter than the truth, too: "no decoder" is
an honest answer only after the container has been read well enough to say
what codec it was that had no decoder.

## What changed

The demux landed with its reference attached, and the reference taught the
fixtures more than the fixtures taught it. Two lessons worth the ink:

**A mux parameter is not a sample-table fact.** The generator muxed 20
packets of 200 frames and expected 20 samples; the sample table said 4000
(`stsz` uniform 2 bytes — ffmpeg writes one sample per PCM frame in a
`mov`), and ffmpeg's own demuxer hands those frames out in packets of 200,
so *both* numbers are true and neither is the other. A fixture whose
expected values come from the parameters that produced it will fail the
first honest reader; the corpus now records the sample table's count and
ffmpeg's packet count as two facts, each graded against itself. The same
lesson arrived from AAC, where the demuxer's 24 packets include the
encoder's delay that the table's 23 entries do not.

**The oracle's independent parser must be written from the specification,
not from the engine.** The first draft of the ISO walk passed its own
fixtures and found no tracks in any of them: it was called on a parent
span, descended into `stbl`, and then its sample-table assembly — which ran
unconditionally at the end of every call — overwrote the descent's answer
with an empty list built from tables it had never read. An independent
parser that shares a structure bug with the engine grades nothing; the one
that caught this was the differential against ffmpeg, which is why the
oracle grew one before the fixtures grew a tolerance.
