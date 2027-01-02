# Phase 1806 — the extension's Layer III loads in the element

Agent: Guillemot. Finding 1806. Roadmap: **Tier 3 row 36, Media**
(AGENTS.md Open tasks row 91) — the wiring half of the piece #1767
landed the decoder for. #1711 wired the element to the demuxed
containers and refused "the extension's layer III" by name, because
then no decoder answered it. #1767 (31 December 2026) landed that
decoder; the element's load path kept refusing anyway. This piece
brings the element's identity into line with the decoder. Base
`01681e5…`.

## Contract and implementation

`media_load_data_media` (`src/js/DomHtmlBindings.cpp`) held the
refusal in three places, one per way MPEG audio reaches the element:

- the ID3-tagged MP3 branch refused `layer == 3 && version != MPEG1`;
- the frame-sync MP3 branch refused the same;
- the TS/PS identity lambda accepted a PES payload only for layers
  I/II and MPEG-1 Layer III, giving the extension's Layer III its own
  refusal sentence.

All three go. A parsed MPEG audio stream now answers by the layer
alone — I, II or III, in MPEG-1 and in the extension — because that
is the identity `decode_mpeg_audio_layers_1_2` answers to, and it has
decoded all of them since #1767. The branches' differing parse-error
handling stays (the ID3 branch refuses a failed parse, the sync
branch falls through to unrecognized); the identity sentence is now
the same in both, and the TS/PS lambda is the one place payloads are
judged.

Nothing else about the answer changes: durations are still the
containers' own arithmetic (the MP3 demuxer's frames ×
samples-per-frame over the rate — 576 a frame in the extension — and
the TS/PS PTS span over the 90 kHz clock), `buffered` and
`currentSrc` are set on load, and refused codecs (vorbis, opus,
flac, AAC, avc1, every WebM codec) still answer the
resource-selection failure with their recorded reason, so `play()`
still rejects `NotSupportedError` for them. `canPlayType` does not
move: it answers what the machine's installed codec tables answer,
not what this engine decodes (#1711's mended comment stands).

Two stale comments the decoder's landing left behind are mended in
passing, both in files this piece already touches: the load path's
header comment named the extension's Layer III among the refused,
and `MediaAudioCodecs.hpp` still documented the entry point as
decoding only Layers I and II with "Layer III stays refused".

## Tests

`tests/suites/1806-the-extensions-layer-iii-loads-in-the-element.cpp`
grades the wiring on the harness suite 1711 built: hand-built
MPEG-2.5 (11025 Hz) and MPEG-2 (22050 Hz) Layer III streams, the
MPEG-2.5 stream behind an empty ID3v2 header, a hand-built TS whose
0x04 audio track carries MPEG-2.5 Layer III PES (PTS span 0.5 s),
and suite 1711's PS with its Layer II frames swapped for Layer III
ones (span 1.0 s) — each loads `HAVE_ENOUGH_DATA` with the container
duration. Suite 1711's extension subcase flips from refusal to load
(4 × 576 / 11025 Hz = 0.209 s), and the corpus's
`media_element_mp3_layer3_data_uri_refused` case becomes
`media_element_mp3_layer3_data_uri_loads_metadata`, mirroring the
MPEG-1 loads case beside it.

## Verification

- Suites 1806, 1711, 1728, 1767 and 1567 pass in-engine, each alone.
- `make verify-media-webgl-codecs`: **38/38** corpus cases, demux
  half clean locally (704/704 without the PyAV wheel; the
  decode-truth arms run against FFmpeg's decode in CI).
- `tools/ci/check_docs.py --base origin/main`: 0 failures.
