# Finding 1624 — a CRC that verified itself

## What was wrong

The oracle's independent TS parser checked every PSI section's
CRC-32/MPEG and still let a wrong slice through: it hashed the section
**including its own CRC** and compared against the four bytes *behind*
the section. The hand-built fixtures passed that check anyway, because
CRC-32/MPEG has the residue property — the CRC of the data followed by
its own CRC is zero — so the wrong slice computed zero and compared
against whatever followed the section, which in a hand-built packet was
exactly zero-stuffing… no: it was the comparison against the next
packet's bytes that failed, and only where the section was followed by
`0xFF` stuffing rather than by more section. The engine-muxed fixture
(the one real muxer wrote) failed the check; every hand-built fixture
passed it.

## What the differential taught

- **A checker that agrees with itself proves nothing about the thing
  checked.** The residue property made the wrong slice self-confirming
  on every fixture whose bytes came from the same convention as the
  checker — and the fixtures' provenance was exactly that. Only the
  fixture whose bytes came from *outside* the convention (ffmpeg's
  muxer, with its stuffing after the section) broke the agreement, and
  that break was the truth. The section length counts its own CRC: the
  hash runs to `3 + length - 4` and the CRC sits right behind it, as
  the engine reads it.
- **`looks_like`'s packet heads bound the refusal fixtures.** The sync
  refusal must break a packet *past* the heads the quick look checks,
  or the file is NotMpegTs before the walk ever refuses it — the first
  draft's fixture broke the third packet and the probe answered
  `container=none`, which looked like a probe bug and was a fixture
  bug.
- The landed websocket tests are loopback-flaky in this sandbox: two of
  them failed on a main tip whose CI ran them green, in different runs
  and different tests each time, with none of this piece's files
  anywhere near them. The honest note is in the phase file; CI is the
  arbiter.
