# Finding 1806 — the element kept the decoder's refusal

## What was wrong

#1767 landed the extension's Layer III decoder and removed the
refusal from the decoder's dispatch. The engine decoded MPEG-2 and
MPEG-2.5 Layer III everywhere the decoder is asked — the probe, the
conformance corpus, `decodeAudioData`. But the media element kept
refusing it, because #1711's load path held its own copy of the
refusal: three sites in `media_load_data_media` re-derived the
decoder's identity locally (an ID3 branch, a frame-sync branch, and
the TS/PS payload lambda), and each answered "MPEG audio layer III
in the low-sampling-frequency extension (MPEG-2/2.5) is not decoded"
from a version check nobody had revisited.

Every surface agreed with the stale answer. Suite 1711 asserted the
refusal as its expected outcome; the verifier's corpus carried a
case named `media_element_mp3_layer3_data_uri_refused`; the task
doc's #1711 paragraph listed the extension's Layer III among the
refused codecs; the wiring's own header comment said decodability
was "the codec's identity, the same identity
`decode_mpeg_audio_layers_1_2` … answer[s] to" — while the code above
the comment was not asking that identity at all. CI was green
throughout: a refusal encoded as an expectation is indistinguishable
from a correct one until someone asks whether the reason still
holds.

## What the differential taught

- **A refusal recorded in N places is N pieces to retire.** When
  #1767's decoder landed, the refusal's sentences survived in the
  wiring (×3), a suite, a corpus case, two docs and a header
  comment. The inventory to grep when a "refused by name" piece
  lands is the refusal's own words — `is not decoded`, the codec's
  name — across `src/`, `tests/suites/`, `tests/conformance/` and
  the docs, not just the decoder's dispatch.
- **Identity copied is identity drifted.** The load path's comment
  already stated the principle — decodability is the codec's
  identity — but the code re-derived it per branch. #1806 deletes
  the version checks rather than updating them; the remaining
  branches differ only in parse-error handling, and the TS/PS
  payloads are judged in the one shared lambda.
- **An expectation that encodes a refusal has an expiry date.**
  Suite 1711's extension subcase and the corpus's refused case were
  correct when written and passed silently after they stopped being
  true. The loads case for MPEG-1 Layer III sat directly beside the
  extension's refused case the whole time, as the template for what
  the answer should become.
