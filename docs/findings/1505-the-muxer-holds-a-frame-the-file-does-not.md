# Finding 1505 — the muxer holds a frame the file does not

## What was wrong

The demux landed with three graders (manifest, independent parser,
ffmpeg), and two of them disagreed about how many frames a VP8 WebM holds:
the file's blocks carry ten frames, and ffmpeg's demuxer hands out eleven
packets. Neither is wrong — libvpx's encoder keeps an alt-ref frame the
multiplexer does not write, and the demuxer reconstructs it from the
codec's own state. The container's truth and the decoder's reconstruction
are different facts about the same bytes.

## What changed

The manifest records both numbers — `frames` (the blocks' own, read by a
spec walk that counts laced frames) and `pyav_packets` (ffmpeg's count) —
and each is graded against itself and against the engine's read of the
blocks. A fixture whose expectation had been "whatever ffmpeg says" would
have made the engine wrong for reading the file honestly, which is
exactly the failure the Phase 1464 lesson warned about; this is the same
lesson arriving from the other direction, where the reference knows more
than the file does.

Two smaller mends came out of the same differential: the generator's
EBML writer ORed an extra length marker into every element ID (a Matroska
ID already carries its marker — 0x4286 is a two-byte ID, not a three-byte
one), which taught the fixtures to disagree with every honest reader; and
the probe's fallback for bytes no container recognises now answers
`container=none` and says so in the manifest, because a WebM parser's
refusal of bytes that are not EBML is not a WebM fact — the unit suite
grades that refusal directly, where the parser is the only reader.
