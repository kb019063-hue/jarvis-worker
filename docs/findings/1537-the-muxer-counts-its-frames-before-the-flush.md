# Finding 1537 — the muxer counts its frames before the flush

## What was wrong

The MP3 demux landed with the same three graders as the pieces before
it, and two of them disagreed about how many frames a one-second
libmp3lame file holds: the file carries 41 frames (the walk counts them
from the headers), and the Xing header inside the first frame says 40.
Neither is wrong. The multiplexer writes the Xing header into the first
frame before the encoder's final flush — a count of the encoder's
output at tag-writing time, not of the file — and the flush frame lands
after it, uncounted. It is Finding 1505's lesson mirrored: there the
reference knew more than the file (ffmpeg reconstructed an alt-ref
frame the muxer never wrote); here the file knows more than its own
tag. The manifest records both numbers as the separate facts they are —
`frames` (the file's, graded against the engine and the independent
walk) and `xing_frames`/`xing_bytes` (the muxer's, graded as recorded)
— and ffmpeg's own duration, shorter than the frames' arithmetic by
the encoder's delay, is likewise recorded beside the engine's.

## What changed

Three smaller mends came out of the same differential:

- The channel mode lives in the **fourth** header byte's top bits. The
  first draft read it from the third byte, whose low bits are the
  private and extension flags — which misread every file whose third
  byte's low bits were zero as stereo. The tables put mode in byte 4,
  and the fixtures caught the misreading.
- The oracle's `pyav_demux` read the container's duration **after**
  closing it (PyAV refuses the attribute then) and counted packets from
  an audio-only walk, which zeroes a video-only WebM's count. Both are
  latent bugs the landed WebM piece never met, because CI's Python has
  no PyAV and the differential only answers where the wheel is
  installed — worth recording, because "green in CI" there meant "not
  exercised" for exactly these lines.
- `media_check`'s probe branches must sit before the `container=none`
  fallthrough, and each must end with its own `return` — the first
  draft's move left the MP3 branch swallowing the fallthrough, so every
  MP3 probe also answered `container=none`, and bytes no container
  recognised answered nothing at all. The same rule Phase 1505's
  finding recorded, arriving again from the other side.
